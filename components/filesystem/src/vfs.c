#include "filesystem.h"
#include "flash.h"
#include "sdcard.h"

#include "esp_log.h"
#include "sdkconfig.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/unistd.h>
#include <time.h>

static const char *const TAG = "vfs";

/* Test seam: allow host tests to inject POSIX/FS backend operations. */
#ifndef VFS_OPENDIR
#define VFS_OPENDIR opendir
#endif
#ifndef VFS_READDIR
#define VFS_READDIR readdir
#endif
#ifndef VFS_CLOSEDIR
#define VFS_CLOSEDIR closedir
#endif
#ifndef VFS_STAT
#define VFS_STAT stat
#endif
#ifndef VFS_MKDIR
#define VFS_MKDIR(path, mode) mkdir((path), (mode))
#endif
#ifndef VFS_RMDIR
#define VFS_RMDIR rmdir
#endif
#ifndef VFS_UNLINK
#define VFS_UNLINK unlink
#endif
#ifndef VFS_RENAME
#define VFS_RENAME rename
#endif
#ifndef VFS_FOPEN
#define VFS_FOPEN fopen
#endif
#ifndef VFS_FREAD
#define VFS_FREAD fread
#endif
#ifndef VFS_FWRITE
#define VFS_FWRITE fwrite
#endif
#ifndef VFS_FCLOSE
#define VFS_FCLOSE fclose
#endif
#ifndef VFS_FFLUSH
#define VFS_FFLUSH fflush
#endif
#ifndef VFS_FERROR
#define VFS_FERROR ferror
#endif
#ifndef VFS_SDCARD_IS_MOUNTED
#define VFS_SDCARD_IS_MOUNTED sdcard_is_mounted
#endif
#ifndef VFS_FLASH_INIT
#define VFS_FLASH_INIT flash_init
#endif
#ifndef VFS_SDCARD_INIT
#define VFS_SDCARD_INIT sdcard_init
#endif

/* Treat clearly invalid early dates (pre-2021, common unsynced defaults) as not synced. */
static bool is_system_time_synced(void)
{
    time_t now = time(NULL);
    if (now == (time_t)-1)
    {
        return false;
    }

    struct tm t;
#if defined(_WIN32) || defined(__MINGW32__)
    if (gmtime_s(&t, &now) != 0)
    {
        return false;
    }
#else
    if (gmtime_r(&now, &t) == NULL)
    {
        return false;
    }
#endif
    return (t.tm_year + 1900) >= 2021;
}

static void mask_unsynced_times(vfs_dir_entry_t *entry, bool time_synced)
{
    if (entry == NULL || time_synced)
    {
        return;
    }
    entry->mtime = 0;
    entry->ctime = 0;
}

esp_err_t filesystem_init(void)
{
    esp_err_t ret = VFS_FLASH_INIT();
    if (ret != ESP_OK)
    {
        return ret;
    }

#if CONFIG_COS_FILESYSTEM_DISABLE_SDCARD
    ESP_LOGI(TAG, "SD card initialization disabled by configuration");
#else
    esp_err_t sd_ret = VFS_SDCARD_INIT();
    if (sd_ret != ESP_OK)
    {
        ESP_LOGI(TAG, "SD card not available (%s)", esp_err_to_name(sd_ret));
    }
#endif

    return ESP_OK;
}

/* ---- File operations ---- */

esp_err_t vfs_list_dir(const char *path, vfs_dir_entry_t *entries, size_t max_entries, size_t *count)
{
    if (path == NULL || entries == NULL || count == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *count = 0;

    /* Virtual root: list available filesystems */
    if (strcmp(path, "/") == 0)
    {
        if (max_entries < 1)
        {
            return ESP_ERR_NO_MEM;
        }
        strncpy(entries[*count].name, "flash", VFS_NAME_MAX);
        entries[*count].size = 0;
        entries[*count].is_dir = true;
        entries[*count].mtime = 0;
        entries[*count].ctime = 0;
        (*count)++;

        if (VFS_SDCARD_IS_MOUNTED())
        {
            if (*count < max_entries)
            {
                strncpy(entries[*count].name, "sdcard", VFS_NAME_MAX);
                entries[*count].size = 0;
                entries[*count].is_dir = true;
                entries[*count].mtime = 0;
                entries[*count].ctime = 0;
                (*count)++;
            }
        }
        return ESP_OK;
    }

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    DIR *dir = VFS_OPENDIR(real_path);
    if (dir == NULL)
    {
        ESP_LOGD(TAG, "Cannot open directory: %s", real_path);
        return ESP_ERR_NOT_FOUND;
    }

    bool time_synced = is_system_time_synced();

    struct dirent *entry;
    while ((entry = VFS_READDIR(dir)) != NULL && *count < max_entries)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        snprintf(entries[*count].name, VFS_NAME_MAX, "%.*s", (int)(VFS_NAME_MAX - 1), entry->d_name);

#ifdef DT_DIR
        entries[*count].is_dir = (entry->d_type == DT_DIR);
#else
        entries[*count].is_dir = false;
#endif
        entries[*count].size = 0;
        entries[*count].mtime = 0;
        entries[*count].ctime = 0;

        /* Skip per-entry stat when time is unsynced to avoid LittleFS metadata-scan
         * stalls on QEMU (evidence: docs/reports/2026-11-12-test-shell-fs-ci-regression-investigation.md).
         * shortcut: unsynced listings report size/mtime=0; restore stat when time-synced or when QEMU FS hang is fixed.
         */
        if (time_synced)
        {
            char entry_path[VFS_PATH_MAX];
            int written = snprintf(entry_path, sizeof(entry_path), "%s/%s", real_path, entry->d_name);
            if (written > 0 && (size_t)written < sizeof(entry_path))
            {
                struct stat st;
                if (VFS_STAT(entry_path, &st) == 0)
                {
                    entries[*count].is_dir = S_ISDIR(st.st_mode);
                    if (S_ISREG(st.st_mode) && st.st_size >= 0)
                    {
                        entries[*count].size = (size_t)st.st_size;
                    }
                    entries[*count].mtime = st.st_mtime;
                    entries[*count].ctime = st.st_ctime;
                }
            }
        }

        mask_unsynced_times(&entries[*count], time_synced);
        (*count)++;
    }

    VFS_CLOSEDIR(dir);
    return ESP_OK;
}

// NOLINTNEXTLINE(readability-non-const-parameter) -- buf is an output buffer filled by fread()
esp_err_t vfs_read_file(const char *path, char *buf, size_t buf_size, size_t *bytes_read)
{
    if (path == NULL || buf == NULL || bytes_read == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *bytes_read = 0;

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    FILE *f = VFS_FOPEN(real_path, "rb");
    if (f == NULL)
    {
        return ESP_ERR_NOT_FOUND;
    }

    *bytes_read = VFS_FREAD(buf, 1, buf_size, f);
    VFS_FCLOSE(f);
    return ESP_OK;
}

esp_err_t vfs_read_file_stream(const char *path, vfs_read_callback_t callback, void *context)
{
    if (path == NULL || callback == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    FILE *f = VFS_FOPEN(real_path, "rb");
    if (f == NULL)
    {
        return ESP_ERR_NOT_FOUND;
    }

    char buf[512];
    do
    {
        size_t bytes_read = VFS_FREAD(buf, 1, sizeof(buf), f);
        if (bytes_read > 0)
        {
            err = callback(buf, bytes_read, context);
            if (err != ESP_OK)
            {
                break;
            }
        }

        if (bytes_read < sizeof(buf))
        {
            if (VFS_FERROR(f))
            {
                err = ESP_FAIL;
            }
            break;
        }
    } while (true);

    if (VFS_FCLOSE(f) != 0 && err == ESP_OK)
    {
        err = ESP_FAIL;
    }
    return err;
}

esp_err_t vfs_write_file(const char *path, const char *data, size_t len)
{
    if (path == NULL || (data == NULL && len > 0))
    {
        return ESP_ERR_INVALID_ARG;
    }

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    ESP_LOGD(TAG, "vfs_write_file: fopen %s", real_path);
    FILE *f = VFS_FOPEN(real_path, "wb");
    ESP_LOGD(TAG, "vfs_write_file: fopen=%p", (void *)f);
    if (f == NULL)
    {
        return ESP_FAIL;
    }

    if (len > 0)
    {
        size_t written = VFS_FWRITE(data, 1, len, f);
        ESP_LOGD(TAG, "vfs_write_file: fwrite=%u/%u", (unsigned)written, (unsigned)len);
        if (written != len)
        {
            VFS_FCLOSE(f);
            return ESP_FAIL;
        }
    }

    int rc = VFS_FCLOSE(f);
    ESP_LOGD(TAG, "vfs_write_file: fclose=%d", rc);
    (void)rc;
    return ESP_OK;
}

static bool vfs_paths_share_mount(const char *first, const char *second)
{
    const char *first_mount_end = strchr(first + 1, '/');
    const char *second_mount_end = strchr(second + 1, '/');
    if (first_mount_end == NULL || second_mount_end == NULL)
    {
        return false;
    }

    size_t first_mount_len = (size_t)(first_mount_end - first);
    size_t second_mount_len = (size_t)(second_mount_end - second);
    if (first_mount_len != second_mount_len)
    {
        return false;
    }
    return strncmp(first, second, first_mount_len) == 0;
}

typedef struct
{
    FILE *dst;
} vfs_copy_context_t;

static esp_err_t vfs_copy_stream_chunk(const void *data, size_t len, void *context)
{
    vfs_copy_context_t *copy_ctx = (vfs_copy_context_t *)context;
    if (VFS_FWRITE(data, 1, len, copy_ctx->dst) != len)
    {
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t vfs_copy_file(const char *source, const char *destination)
{
    if (source == NULL || destination == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    /* Refuse to overwrite an existing destination. */
    if (vfs_exists(destination))
    {
        return ESP_ERR_INVALID_STATE;
    }
    if (!vfs_exists(source))
    {
        return ESP_ERR_NOT_FOUND;
    }
    if (vfs_is_directory(source))
    {
        return ESP_ERR_NOT_FOUND;
    }

    char destination_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(destination, destination_path, sizeof(destination_path));
    if (err != ESP_OK)
    {
        return err;
    }

    FILE *dst = VFS_FOPEN(destination_path, "wb");
    if (dst == NULL)
    {
        return ESP_FAIL;
    }

    vfs_copy_context_t copy_ctx = {.dst = dst};
    err = vfs_read_file_stream(source, vfs_copy_stream_chunk, &copy_ctx);

    if (VFS_FCLOSE(dst) != 0 && err == ESP_OK)
    {
        err = ESP_FAIL;
    }
    if (err != ESP_OK && VFS_UNLINK(destination_path) != 0)
    {
        ESP_LOGE(TAG, "Failed to clean up partial copy: %s", destination_path);
    }

    return err;
}

esp_err_t vfs_rename_file(const char *source, const char *destination)
{
    if (source == NULL || destination == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    char source_path[VFS_PATH_MAX];
    char destination_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(source, source_path, sizeof(source_path));
    if (err != ESP_OK)
    {
        return err;
    }
    err = vfs_resolve_path(destination, destination_path, sizeof(destination_path));
    if (err != ESP_OK)
    {
        return err;
    }

    if (!vfs_paths_share_mount(source_path, destination_path))
    {
        return ESP_ERR_NOT_SUPPORTED;
    }

    struct stat source_stat;
    if (VFS_STAT(source_path, &source_stat) != 0)
    {
        return ESP_ERR_NOT_FOUND;
    }
    if (!S_ISREG(source_stat.st_mode) && !S_ISDIR(source_stat.st_mode))
    {
        return ESP_ERR_INVALID_ARG;
    }

    struct stat destination_stat;
    if (VFS_STAT(destination_path, &destination_stat) == 0)
    {
        return ESP_ERR_INVALID_STATE;
    }
    if (errno != ENOENT)
    {
        return ESP_FAIL;
    }

    return (VFS_RENAME(source_path, destination_path) == 0) ? ESP_OK : ESP_FAIL;
}

esp_err_t vfs_mkdir(const char *path)
{
    if (path == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    ESP_LOGD(TAG, "vfs_mkdir: %s", real_path);
    if (VFS_MKDIR(real_path, 0775) == 0)
    {
        ESP_LOGD(TAG, "vfs_mkdir: ok %s", real_path);
        return ESP_OK;
    }

    if (errno == EEXIST)
    {
        struct stat st;
        if (VFS_STAT(real_path, &st) == 0 && S_ISDIR(st.st_mode))
        {
            return ESP_OK;
        }
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGE(TAG, "mkdir failed: %s (errno=%d)", real_path, errno);
    return ESP_FAIL;
}

esp_err_t vfs_remove(const char *path)
{
    if (path == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    struct stat st;
    if (VFS_STAT(real_path, &st) != 0)
    {
        return ESP_ERR_NOT_FOUND;
    }

    if (S_ISDIR(st.st_mode))
    {
        if (VFS_RMDIR(real_path) != 0)
        {
            ESP_LOGE(TAG, "rmdir failed: %s", real_path);
            return ESP_FAIL;
        }
    }
    else
    {
        if (VFS_UNLINK(real_path) != 0)
        {
            ESP_LOGE(TAG, "unlink failed: %s", real_path);
            return ESP_FAIL;
        }
    }

    return ESP_OK;
}

bool vfs_exists(const char *path)
{
    if (path == NULL)
    {
        return false;
    }

    if (strcmp(path, "/") == 0 || strcmp(path, "/flash") == 0)
    {
        return true;
    }
    if (strcmp(path, "/sdcard") == 0)
    {
        return VFS_SDCARD_IS_MOUNTED();
    }

    char real_path[VFS_PATH_MAX];
    if (vfs_resolve_path(path, real_path, sizeof(real_path)) != ESP_OK)
    {
        return false;
    }

    struct stat st;
    return VFS_STAT(real_path, &st) == 0;
}

esp_err_t vfs_stat(const char *path, bool *is_dir, size_t *size)
{
    if (path == NULL || is_dir == NULL || size == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *is_dir = false;
    *size = 0;

    if (strcmp(path, "/") == 0 || strcmp(path, "/flash") == 0)
    {
        *is_dir = true;
        return ESP_OK;
    }
    if (strcmp(path, "/sdcard") == 0)
    {
        if (!VFS_SDCARD_IS_MOUNTED())
        {
            return ESP_ERR_NOT_FOUND;
        }
        *is_dir = true;
        return ESP_OK;
    }

    char real_path[VFS_PATH_MAX];
    esp_err_t err = vfs_resolve_path(path, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        return err;
    }

    struct stat st;
    if (VFS_STAT(real_path, &st) != 0)
    {
        return ESP_ERR_NOT_FOUND;
    }
    if (S_ISDIR(st.st_mode))
    {
        *is_dir = true;
        return ESP_OK;
    }
    if (st.st_size < 0)
    {
        return ESP_FAIL;
    }

    *size = (size_t)st.st_size;
    return ESP_OK;
}

bool vfs_is_directory(const char *path)
{
    if (path == NULL)
    {
        return false;
    }

    if (strcmp(path, "/") == 0 || strcmp(path, "/flash") == 0)
    {
        return true;
    }
    if (strcmp(path, "/sdcard") == 0)
    {
        return VFS_SDCARD_IS_MOUNTED();
    }

    char real_path[VFS_PATH_MAX];
    if (vfs_resolve_path(path, real_path, sizeof(real_path)) != ESP_OK)
    {
        return false;
    }

    struct stat st;
    if (VFS_STAT(real_path, &st) != 0)
    {
        return false;
    }
    return S_ISDIR(st.st_mode);
}
