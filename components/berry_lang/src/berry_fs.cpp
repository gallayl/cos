extern "C"
{
#include "esp_err.h"
#include "filesystem.h"
    const char *shell_get_cwd(void);
}

#include "berry_internal.h"
#include "berry_json_internal.h"
#include "berry_vm_helpers.h"

extern "C"
{
#include "be_gc.h"
#include "be_module.h"
#include "berry.h"
}

#include <cstdlib>
#include <cstring>
#include <limits>

namespace
{
constexpr size_t SCRIPT_TEXT_MAX = 4096;

int push_fs_error(bvm *vm, esp_err_t err)
{
    be_newobject(vm, "map");
    map_set_bool(vm, "ok", false);
    map_set_string(vm, "error", esp_err_to_name(err));
    be_pop(vm, 1);
    be_return(vm);
}

bool path_has_prefix(const char *path)
{
    if (path == nullptr || path[0] == '\0')
    {
        return false;
    }
    if (path[0] == '/')
    {
        return true;
    }
    return path[0] == '.' && path[1] == '/';
}

bool read_script_path(bvm *vm, char *resolved, esp_err_t *error)
{
    if (be_top(vm) < 1 || !be_isstring(vm, 1))
    {
        *error = ESP_ERR_INVALID_ARG;
        return false;
    }

    const char *path = be_tostring(vm, 1);
    if (!path_has_prefix(path))
    {
        be_raise(vm, "value_error", "path must start with '/' or './'");
    }

    const esp_err_t composed = vfs_compose_script_path(current_script_path(), path, resolved, VFS_PATH_MAX);
    if (composed == ESP_ERR_INVALID_STATE)
    {
        be_raise(vm, "value_error", "relative paths need a script file");
    }
    if (composed == ESP_ERR_INVALID_ARG)
    {
        be_raise(vm, "value_error", "path escapes the filesystem root");
    }
    if (composed == ESP_ERR_INVALID_SIZE)
    {
        be_raise(vm, "value_error", "path is too long");
    }
    if (composed != ESP_OK)
    {
        be_raise(vm, "value_error", "path must start with '/' or './'");
    }
    if (!vfs_is_virtual_path(resolved))
    {
        *error = ESP_ERR_INVALID_ARG;
        return false;
    }

    *error = ESP_OK;
    return true;
}

int push_write_status(bvm *vm, esp_err_t err)
{
    if (err == ESP_OK)
    {
        be_pushbool(vm, 1);
    }
    else
    {
        be_pushstring(vm, esp_err_to_name(err));
    }
    be_return(vm);
}

int native_fs_list(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_fs_error(vm, path_error);
    }

    auto *entries = static_cast<vfs_dir_entry_t *>(std::malloc(VFS_ENTRIES_MAX * sizeof(vfs_dir_entry_t)));
    if (entries == nullptr)
    {
        be_newobject(vm, "map");
        map_set_bool(vm, "ok", false);
        map_set_string(vm, "error", esp_err_to_name(ESP_ERR_NO_MEM));
        be_pop(vm, 1);
        be_return(vm);
    }
    size_t count = 0;
    const esp_err_t err = vfs_list_dir(resolved, entries, VFS_ENTRIES_MAX, &count);
    if (err != ESP_OK)
    {
        std::free(entries);
        be_newobject(vm, "map");
        map_set_bool(vm, "ok", false);
        map_set_string(vm, "error", esp_err_to_name(err));
        be_pop(vm, 1);
        be_return(vm);
    }

    vfs_dir_entry_t *listed = nullptr;
    if (count > 0)
    {
        listed = static_cast<vfs_dir_entry_t *>(std::malloc(count * sizeof(vfs_dir_entry_t)));
        if (listed == nullptr)
        {
            std::free(entries);
            be_newobject(vm, "map");
            map_set_bool(vm, "ok", false);
            map_set_string(vm, "error", esp_err_to_name(ESP_ERR_NO_MEM));
            be_pop(vm, 1);
            be_return(vm);
        }
        std::memcpy(listed, entries, count * sizeof(vfs_dir_entry_t));
    }
    std::free(entries);

    // shortcut: listed leaks if Berry longjmps during construction, freed on normal return only
    be_newobject(vm, "list"); // [list_inst, list_p]
    for (size_t index = 0; index < count; ++index)
    {
        be_newobject(vm, "map"); // [list_inst, list_p, entry_inst, entry_p]
        map_set_string(vm, "name", listed[index].name);
        map_set_number(vm, "size", static_cast<double>(listed[index].size));
        map_set_bool(vm, "is_dir", listed[index].is_dir);
        map_set_number(vm, "mtime", static_cast<double>(listed[index].mtime));
        map_set_number(vm, "ctime", static_cast<double>(listed[index].ctime));
        be_pop(vm, 1);        // pop entry_p, keep entry_inst
        be_data_push(vm, -2); // push entry_inst into list_p
        be_pop(vm, 1);        // pop entry_inst
    }
    std::free(listed);

    be_newobject(vm, "map"); // [list_inst, list_p, res_inst, res_p]
    map_set_bool(vm, "ok", true);
    be_pushstring(vm, "entries");
    be_pushvalue(vm, -5);   // copy list_inst
    be_data_insert(vm, -3); // insert into res_p
    be_pop(vm, 2);          // pop list_inst copy, "entries"
    be_remove(vm, -4);      // remove list_inst
    be_remove(vm, -3);      // remove list_p
    map_set_number(vm, "count", static_cast<double>(count));
    be_pop(vm, 1); // pop res_p, return res_inst
    be_return(vm);
}

int native_fs_cwd(bvm *vm)
{
    if (be_top(vm) != 0)
    {
        be_raise(vm, "value_error", "fs.cwd() takes no arguments");
        be_return(vm);
    }

    const char *cwd = shell_get_cwd();
    be_pushstring(vm, cwd != nullptr ? cwd : "/");
    be_return(vm);
}

int native_fs_read_text(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_fs_error(vm, path_error);
    }

    bool is_dir = false;
    size_t file_size = 0;
    esp_err_t err = vfs_stat(resolved, &is_dir, &file_size);
    if (err != ESP_OK)
    {
        return push_fs_error(vm, err);
    }
    if (is_dir)
    {
        return push_fs_error(vm, ESP_ERR_INVALID_ARG);
    }
    if (file_size > SCRIPT_TEXT_MAX)
    {
        return push_fs_error(vm, ESP_ERR_INVALID_SIZE);
    }

    char *buffer = static_cast<char *>(std::malloc(file_size + 1));
    if (buffer == nullptr)
    {
        return push_fs_error(vm, ESP_ERR_NO_MEM);
    }

    size_t bytes_read = 0;
    err = file_size == 0 ? ESP_OK : vfs_read_file(resolved, buffer, file_size, &bytes_read);
    if (err != ESP_OK || bytes_read != file_size || std::memchr(buffer, '\0', bytes_read) != nullptr)
    {
        std::free(buffer);
        return push_fs_error(vm, err != ESP_OK ? err : ESP_ERR_INVALID_ARG);
    }

    buffer[bytes_read] = '\0';
    be_newobject(vm, "map");
    map_set_bool(vm, "ok", true);
    map_set_string(vm, "text", buffer);
    std::free(buffer);
    be_pop(vm, 1);
    be_return(vm);
}

int native_fs_write_text(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_write_status(vm, path_error);
    }
    if (be_top(vm) < 2 || !be_isstring(vm, 2))
    {
        return push_write_status(vm, ESP_ERR_INVALID_ARG);
    }

    const int length = be_strlen(vm, 2);
    if (length < 0 || static_cast<size_t>(length) > SCRIPT_TEXT_MAX)
    {
        return push_write_status(vm, ESP_ERR_INVALID_SIZE);
    }
    const char *text = be_tostring(vm, 2);
    if (text == nullptr)
    {
        return push_write_status(vm, ESP_ERR_INVALID_ARG);
    }
    return push_write_status(vm, vfs_write_file(resolved, text, static_cast<size_t>(length)));
}

int native_fs_read_json(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_fs_error(vm, path_error);
    }

    bool is_dir = false;
    size_t file_size = 0;
    esp_err_t err = vfs_stat(resolved, &is_dir, &file_size);
    if (err != ESP_OK)
    {
        return push_fs_error(vm, err);
    }
    if (is_dir || file_size == 0)
    {
        return push_fs_error(vm, ESP_ERR_INVALID_ARG);
    }
    if (file_size > SCRIPT_TEXT_MAX)
    {
        return push_fs_error(vm, ESP_ERR_INVALID_SIZE);
    }

    char *buffer = static_cast<char *>(std::malloc(file_size + 1));
    if (buffer == nullptr)
    {
        return push_fs_error(vm, ESP_ERR_NO_MEM);
    }

    size_t bytes_read = 0;
    err = vfs_read_file(resolved, buffer, file_size, &bytes_read);
    if (err != ESP_OK || bytes_read != file_size || std::memchr(buffer, '\0', bytes_read) != nullptr)
    {
        std::free(buffer);
        return push_fs_error(vm, err != ESP_OK ? err : ESP_ERR_INVALID_ARG);
    }

    const char *begin = buffer;
    const char *end = buffer + bytes_read;
    while (begin < end && berry_json_whitespace(*begin))
    {
        ++begin;
    }
    while (end > begin && berry_json_whitespace(end[-1]))
    {
        --end;
    }
    const size_t trimmed_len = static_cast<size_t>(end - begin);
    const bool json_null = trimmed_len == 4 && std::memcmp(begin, "null", 4) == 0;
    if (trimmed_len == 0)
    {
        std::free(buffer);
        return push_fs_error(vm, ESP_ERR_INVALID_ARG);
    }

    be_pushnstring(vm, begin, trimmed_len);
    std::free(buffer);
    const int source_index = be_absindex(vm, -1);
    if (!berry_json_call_method(vm, "load", source_index))
    {
        be_remove(vm, source_index);
        return push_fs_error(vm, ESP_FAIL);
    }
    if (be_isnil(vm, -1) && !json_null)
    {
        be_pop(vm, 2);
        return push_fs_error(vm, ESP_ERR_INVALID_ARG);
    }

    const int value_index = be_absindex(vm, -1);
    be_newobject(vm, "map");
    map_set_bool(vm, "ok", true);
    be_pushstring(vm, "value");
    be_pushvalue(vm, value_index);
    be_data_insert(vm, -3);
    be_pop(vm, 2);
    be_pop(vm, 1);
    be_remove(vm, value_index);
    be_remove(vm, source_index);
    be_return(vm);
}

int native_fs_write_json(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_write_status(vm, path_error);
    }
    if (be_top(vm) < 2 || !berry_json_value(vm, 2))
    {
        return push_write_status(vm, ESP_ERR_INVALID_ARG);
    }
    if (!berry_json_call_method(vm, "dump", 2) || !be_isstring(vm, -1))
    {
        if (be_top(vm) > 2)
        {
            be_pop(vm, be_top(vm) - 2);
        }
        return push_write_status(vm, ESP_FAIL);
    }

    const int length = be_strlen(vm, -1);
    const char *encoded = be_tostring(vm, -1);
    if (length < 0 || encoded == nullptr || static_cast<size_t>(length) > SCRIPT_TEXT_MAX)
    {
        be_pop(vm, 1);
        return push_write_status(vm, ESP_ERR_INVALID_SIZE);
    }

    const esp_err_t err = vfs_write_file(resolved, encoded, static_cast<size_t>(length));
    be_pop(vm, 1);
    return push_write_status(vm, err);
}

int native_fs_exists(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (be_top(vm) < 1 || !be_isstring(vm, 1))
    {
        be_raise(vm, "value_error", "path must be a string");
    }
    if (!read_script_path(vm, resolved, &path_error))
    {
        (void)path_error;
        be_pushbool(vm, 0);
        be_return(vm);
    }
    be_pushbool(vm, vfs_exists(resolved) ? 1 : 0);
    be_return(vm);
}

int native_fs_is_dir(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (be_top(vm) < 1 || !be_isstring(vm, 1))
    {
        be_raise(vm, "value_error", "path must be a string");
    }
    if (!read_script_path(vm, resolved, &path_error))
    {
        (void)path_error;
        be_pushbool(vm, 0);
        be_return(vm);
    }
    be_pushbool(vm, vfs_is_directory(resolved) ? 1 : 0);
    be_return(vm);
}

int native_fs_is_file(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (be_top(vm) < 1 || !be_isstring(vm, 1))
    {
        be_raise(vm, "value_error", "path must be a string");
    }
    if (!read_script_path(vm, resolved, &path_error))
    {
        (void)path_error;
        be_pushbool(vm, 0);
        be_return(vm);
    }

    bool is_dir = false;
    size_t file_size = 0;
    const bool file = vfs_stat(resolved, &is_dir, &file_size) == ESP_OK && !is_dir;
    be_pushbool(vm, file ? 1 : 0);
    be_return(vm);
}

int native_fs_size(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_fs_error(vm, path_error);
    }

    bool is_dir = false;
    size_t file_size = 0;
    const esp_err_t err = vfs_stat(resolved, &is_dir, &file_size);
    if (err != ESP_OK)
    {
        return push_fs_error(vm, err);
    }
    if (is_dir)
    {
        return push_fs_error(vm, ESP_ERR_INVALID_ARG);
    }
    if (file_size > static_cast<size_t>(std::numeric_limits<bint>::max()))
    {
        return push_fs_error(vm, ESP_ERR_INVALID_SIZE);
    }

    be_newobject(vm, "map");
    map_set_bool(vm, "ok", true);
    map_set_int(vm, "size", static_cast<bint>(file_size));
    be_pop(vm, 1);
    be_return(vm);
}

int native_fs_storage_info(bvm *vm)
{
    if (be_top(vm) != 0)
    {
        be_raise(vm, "value_error", "fs.storage_info() takes no arguments");
        be_return(vm);
    }

    be_newobject(vm, "map");
    map_set_number(vm, "flash_total", static_cast<double>(flash_get_total_bytes()));
    map_set_number(vm, "flash_used", static_cast<double>(flash_get_used_bytes()));

    const bool mounted = sdcard_is_mounted();
    map_set_bool(vm, "sd_mounted", mounted);
    if (mounted)
    {
        const char *sd_type = sdcard_get_type_name();
        map_set_string(vm, "sd_type", sd_type != nullptr ? sd_type : "");
        map_set_number(vm, "sd_total", static_cast<double>(sdcard_get_total_bytes()));
        map_set_number(vm, "sd_used", static_cast<double>(sdcard_get_used_bytes()));
    }
    else
    {
        map_set_string(vm, "sd_type", "");
        map_set_number(vm, "sd_total", 0.0);
        map_set_number(vm, "sd_used", 0.0);
    }

    be_pop(vm, 1);
    be_return(vm);
}

int native_fs_mkdir(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_write_status(vm, path_error);
    }
    return push_write_status(vm, vfs_mkdir(resolved));
}

int native_fs_remove(bvm *vm)
{
    char resolved[VFS_PATH_MAX];
    esp_err_t path_error = ESP_OK;
    if (!read_script_path(vm, resolved, &path_error))
    {
        return push_write_status(vm, path_error);
    }
    return push_write_status(vm, vfs_remove(resolved));
}

// NOLINTNEXTLINE(readability-identifier-naming) - Berry native module attribute table name
static bntvmodobj_t const kFsAttrs[] = {
    be_native_module_function("cwd", native_fs_cwd),
    be_native_module_function("list", native_fs_list),
    be_native_module_function("read_text", native_fs_read_text),
    be_native_module_function("write_text", native_fs_write_text),
    be_native_module_function("read_json", native_fs_read_json),
    be_native_module_function("write_json", native_fs_write_json),
    be_native_module_function("exists", native_fs_exists),
    be_native_module_function("is_dir", native_fs_is_dir),
    be_native_module_function("is_file", native_fs_is_file),
    be_native_module_function("size", native_fs_size),
    be_native_module_function("mkdir", native_fs_mkdir),
    be_native_module_function("remove", native_fs_remove),
    be_native_module_function("storage_info", native_fs_storage_info),
};
} // namespace

// NOLINTNEXTLINE(readability-identifier-naming) - Berry native module symbol required by runtime/module table
extern "C" const bntvmodule_t be_native_module_fs = {
    "fs",
    kFsAttrs,
    sizeof(kFsAttrs) / sizeof(kFsAttrs[0]),
    nullptr,
};
