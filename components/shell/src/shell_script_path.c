#include "shell_script_internal.h"

#include "filesystem.h"
#include "shell.h"

#include "esp_console.h"
#include "esp_log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const TAG = "shell_script";

#define PATH_FILE "/flash/.cos_path"
#define PATH_MAX_ENTRIES 8
#define PATH_FILE_MAX (PATH_MAX_ENTRIES * (VFS_PATH_MAX + 1))

static char s_path_dirs[PATH_MAX_ENTRIES][VFS_PATH_MAX];
static size_t s_path_count;

static esp_err_t normalize_path_dir(const char *input, char *normalized, size_t len)
{
    if (input == NULL || normalized == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = shell_resolve_relative(input, normalized, len);
    if (err != ESP_OK)
    {
        return err;
    }

    if (strcmp(normalized, "/") != 0)
    {
        size_t nlen = strlen(normalized);
        if (nlen > 1 && normalized[nlen - 1] == '/')
        {
            normalized[nlen - 1] = '\0';
        }
    }
    return ESP_OK;
}

static int find_path_entry(const char *normalized)
{
    for (size_t i = 0; i < s_path_count; i++)
    {
        if (strcmp(s_path_dirs[i], normalized) == 0)
        {
            return (int)i;
        }
    }
    return -1;
}

static esp_err_t save_path_config(void)
{
    char contents[PATH_FILE_MAX];
    size_t length = 0;

    for (size_t i = 0; i < s_path_count; i++)
    {
        int written = snprintf(contents + length, sizeof(contents) - length, "%s\n", s_path_dirs[i]);
        if (written < 0 || (size_t)written >= sizeof(contents) - length)
        {
            return ESP_ERR_INVALID_SIZE;
        }
        length += (size_t)written;
    }

    return vfs_write_file(PATH_FILE, contents, length);
}

void shell_script_path_load_config(void)
{
    memset(s_path_dirs, 0, sizeof(s_path_dirs));
    s_path_count = 0;
    if (!vfs_exists(PATH_FILE))
    {
        return;
    }

    char contents[PATH_FILE_MAX + 1];
    size_t length = 0;
    esp_err_t err = vfs_read_file(PATH_FILE, contents, sizeof(contents) - 1, &length);
    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "Could not read %s: %s", PATH_FILE, esp_err_to_name(err));
        return;
    }
    contents[length] = '\0';

    char *line = contents;
    while (*line != '\0' && s_path_count < PATH_MAX_ENTRIES)
    {
        char *end = strchr(line, '\n');
        if (end != NULL)
        {
            *end = '\0';
        }
        size_t line_len = strlen(line);
        if (line_len > 0 && line[line_len - 1] == '\r')
        {
            line[--line_len] = '\0';
        }

        if (line_len > 0)
        {
            char normalized[VFS_PATH_MAX];
            if (normalize_path_dir(line, normalized, sizeof(normalized)) == ESP_OK && normalized[0] == '/' &&
                find_path_entry(normalized) < 0)
            {
                snprintf(s_path_dirs[s_path_count], VFS_PATH_MAX, "%.*s", VFS_PATH_MAX - 1, normalized);
                s_path_count++;
            }
            else
            {
                ESP_LOGW(TAG, "Ignoring invalid path entry: %s", line);
            }
        }

        if (end == NULL)
        {
            break;
        }
        line = end + 1;
    }
}

static void print_path_usage(void)
{
    printf("Usage: path [list|add <directory>|remove <directory>|clear]\n");
}

static int cmd_path(int argc, char **argv)
{
    if (argc == 1 || (argc == 2 && strcmp(argv[1], "list") == 0))
    {
        if (s_path_count == 0)
        {
            printf("(empty)\n");
        }
        else
        {
            for (size_t i = 0; i < s_path_count; i++)
            {
                printf("%s\n", s_path_dirs[i]);
            }
        }
        return 0;
    }

    if (argc == 2 && strcmp(argv[1], "clear") == 0)
    {
        char saved[PATH_MAX_ENTRIES][VFS_PATH_MAX];
        size_t saved_count = s_path_count;
        memcpy(saved, s_path_dirs, sizeof(saved));
        s_path_count = 0;
        memset(s_path_dirs, 0, sizeof(s_path_dirs));
        esp_err_t err = save_path_config();
        if (err != ESP_OK)
        {
            s_path_count = saved_count;
            memcpy(s_path_dirs, saved, sizeof(saved));
            printf("path: could not save configuration: %s\n", esp_err_to_name(err));
            return 1;
        }
        return 0;
    }

    if (argc == 3 && strcmp(argv[1], "add") == 0)
    {
        char normalized[VFS_PATH_MAX];
        esp_err_t err = normalize_path_dir(argv[2], normalized, sizeof(normalized));
        if (err != ESP_OK)
        {
            printf("path: invalid directory '%s': %s\n", argv[2], esp_err_to_name(err));
            return 1;
        }
        if (!vfs_is_directory(normalized))
        {
            printf("path: '%s' is not an available directory\n", normalized);
            return 1;
        }
        if (find_path_entry(normalized) >= 0)
        {
            return 0;
        }
        if (s_path_count >= PATH_MAX_ENTRIES)
        {
            printf("path: maximum of %u directories reached\n", (unsigned)PATH_MAX_ENTRIES);
            return 1;
        }

        char saved[PATH_MAX_ENTRIES][VFS_PATH_MAX];
        size_t saved_count = s_path_count;
        memcpy(saved, s_path_dirs, sizeof(saved));
        snprintf(s_path_dirs[s_path_count], VFS_PATH_MAX, "%.*s", VFS_PATH_MAX - 1, normalized);
        s_path_count++;
        err = save_path_config();
        if (err != ESP_OK)
        {
            s_path_count = saved_count;
            memcpy(s_path_dirs, saved, sizeof(saved));
            printf("path: could not save configuration: %s\n", esp_err_to_name(err));
            return 1;
        }
        return 0;
    }

    if (argc == 3 && strcmp(argv[1], "remove") == 0)
    {
        char normalized[VFS_PATH_MAX];
        esp_err_t err = normalize_path_dir(argv[2], normalized, sizeof(normalized));
        if (err != ESP_OK)
        {
            printf("path: invalid directory '%s': %s\n", argv[2], esp_err_to_name(err));
            return 1;
        }
        int index = find_path_entry(normalized);
        if (index < 0)
        {
            printf("path: '%s' not found\n", normalized);
            return 1;
        }

        char saved[PATH_MAX_ENTRIES][VFS_PATH_MAX];
        size_t saved_count = s_path_count;
        memcpy(saved, s_path_dirs, sizeof(saved));
        memmove(&s_path_dirs[index], &s_path_dirs[index + 1],
                (s_path_count - (size_t)index - 1) * sizeof(s_path_dirs[0]));
        memset(&s_path_dirs[s_path_count - 1], 0, sizeof(s_path_dirs[0]));
        s_path_count--;
        err = save_path_config();
        if (err != ESP_OK)
        {
            s_path_count = saved_count;
            memcpy(s_path_dirs, saved, sizeof(saved));
            printf("path: could not save configuration: %s\n", esp_err_to_name(err));
            return 1;
        }
        return 0;
    }

    print_path_usage();
    return 1;
}

size_t shell_script_path_count(void)
{
    return s_path_count;
}

const char *shell_script_path_get(size_t index)
{
    if (index >= s_path_count)
    {
        return NULL;
    }
    return s_path_dirs[index];
}

esp_err_t shell_script_path_register_cmd(void)
{
    const esp_console_cmd_t path_command = {
        .command = "path",
        .help = "List or configure script search directories",
        .hint = "[list|add <directory>|remove <directory>|clear]",
        .func = &cmd_path,
    };
    return esp_console_cmd_register(&path_command);
}