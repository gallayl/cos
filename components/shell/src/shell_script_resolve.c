#include "shell_script_internal.h"

#include "filesystem.h"
#include "shell.h"

#include "esp_console.h"

#include <stdio.h>
#include <string.h>

bool shell_script_is_explicit_token(const char *token)
{
    // NOLINTNEXTLINE(readability-implicit-bool-conversion)
    return (token != NULL) && (strchr(token, '/') !=
                               NULL); // NOLINT(readability-implicit-bool-conversion) - preserve existing behavior/types
}

static bool has_be_extension(const char *name)
{
    if (name == NULL)
    {
        return false;
    }
    size_t len = strlen(name);
    // NOLINTNEXTLINE(readability-implicit-bool-conversion)
    return (len >= 3) && (strcmp(name + len - 3, ".be") ==
                          0); // NOLINT(readability-implicit-bool-conversion) - preserve existing behavior/types
}

static esp_err_t join_script_candidate(const char *dir, const char *name, char *out, size_t len)
{
    if (strcmp(dir, "/") == 0)
    {
        return snprintf(out, len, "/%s", name) < (int)len ? ESP_OK : ESP_ERR_INVALID_SIZE;
    }
    return snprintf(out, len, "%s/%s", dir, name) < (int)len ? ESP_OK : ESP_ERR_INVALID_SIZE;
}

static esp_err_t script_candidate_name(const char *token, bool explicit_path, char *name, size_t len)
{
    if (token == NULL || name == NULL || len == 0)
    {
        return ESP_ERR_INVALID_ARG;
    }

    if (has_be_extension(token))
    {
        return snprintf(name, len, "%s", token) < (int)len ? ESP_OK : ESP_ERR_INVALID_SIZE;
    }

    return snprintf(name, len, "%s.be", token) < (int)len ? ESP_OK : ESP_ERR_INVALID_SIZE;
    (void)explicit_path;
}

static esp_err_t resolve_explicit_script(const char *token, char *resolved, size_t len, bool *found)
{
    *found = false;
    char with_ext[VFS_PATH_MAX];
    esp_err_t err = script_candidate_name(token, true, with_ext, sizeof(with_ext));
    if (err != ESP_OK)
    {
        return err;
    }
    err = shell_resolve_relative(with_ext, resolved, len);
    if (err != ESP_OK)
    {
        return err;
    }
    if (vfs_exists(resolved))
    {
        if (vfs_is_directory(resolved))
        {
            return ESP_ERR_INVALID_ARG;
        }
        *found = true;
        return ESP_OK;
    }
    return ESP_OK;
}

static esp_err_t resolve_script_token(const char *token, bool explicit_path, char *resolved, size_t len, bool *found)
{
    *found = false;
    if (token == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    if (explicit_path)
    {
        return resolve_explicit_script(token, resolved, len, found);
    }

    char name[VFS_PATH_MAX];
    esp_err_t err = script_candidate_name(token, false, name, sizeof(name));
    if (err != ESP_OK)
    {
        return err;
    }

    char candidate[VFS_PATH_MAX];
    err = join_script_candidate(shell_get_cwd(), name, candidate, sizeof(candidate));
    if (err != ESP_OK)
    {
        return err;
    }
    // NOLINTNEXTLINE(readability-implicit-bool-conversion)
    if (vfs_exists(candidate) &&
        !vfs_is_directory(candidate)) // NOLINT(readability-implicit-bool-conversion, readability-simplify-boolean-expr)
                                      // - preserve existing behavior/types
    {
        snprintf(resolved, len, "%.*s", (int)(len - 1), candidate);
        *found = true;
        return ESP_OK;
    }

    for (size_t i = 0; i < shell_script_path_count(); i++)
    {
        const char *dir = shell_script_path_get(i);
        if (dir == NULL)
        {
            continue;
        }
        err = join_script_candidate(dir, name, candidate, sizeof(candidate));
        if (err != ESP_OK)
        {
            return err;
        }
        if (vfs_exists(candidate))
        {
            if (vfs_is_directory(candidate))
            {
                continue;
            }
            snprintf(resolved, len, "%.*s", (int)(len - 1), candidate);
            *found = true;
            return ESP_OK;
        }
    }

    /* Built-in default stock script location (searched last). */
    err = join_script_candidate("/flash/scripts", name, candidate, sizeof(candidate));
    if (err != ESP_OK)
    {
        return err;
    }
    // NOLINTNEXTLINE(readability-implicit-bool-conversion)
    if (vfs_exists(candidate) &&
        !vfs_is_directory(candidate)) // NOLINT(readability-implicit-bool-conversion, readability-simplify-boolean-expr)
    {
        snprintf(resolved, len, "%.*s", (int)(len - 1), candidate);
        *found = true;
        return ESP_OK;
    }

    return ESP_OK;
}

esp_err_t shell_script_resolve_command(int argc, char **argv, bool explicit_path, char *resolved, size_t len,
                                       bool *found)
{
    (void)argc;
    if (argv == NULL || argv[0] == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    return resolve_script_token(argv[0], explicit_path, resolved, len, found);
}

void shell_script_print_search_locations(void)
{
    printf("  %s\n", shell_get_cwd());
    for (size_t i = 0; i < shell_script_path_count(); i++)
    {
        const char *dir = shell_script_path_get(i);
        if (dir != NULL)
        {
            printf("  %s\n", dir);
        }
    }
    printf("  /flash/scripts\n");
}

static void print_which_usage(void)
{
    printf("Usage: which <name-or-path>\n");
}

static int cmd_which(int argc, char **argv)
{
    if (argc != 2)
    {
        print_which_usage();
        return 1;
    }

    const char *token = argv[1];
    const bool explicit_path = shell_script_is_explicit_token(token);
    char resolved[VFS_PATH_MAX];
    resolved[0] = '\0';
    bool found = false;
    esp_err_t err = resolve_script_token(token, explicit_path, resolved, sizeof(resolved), &found);
    if (err != ESP_OK)
    {
        printf("which: %s: %s\n", token, esp_err_to_name(err));
        if (explicit_path)
        {
            printf("Searched explicit path: %s\n", resolved[0] != '\0' ? resolved : token);
        }
        else
        {
            printf("Searched locations:\n");
            shell_script_print_search_locations();
        }
        return 1;
    }
    if (found)
    {
        printf("%s\n", resolved);
        return 0;
    }

    if (explicit_path)
    {
        printf("which: %s: not found\n", token);
        printf("Searched explicit path: %s\n", resolved[0] != '\0' ? resolved : token);
    }
    else
    {
        printf("which: %s: not found\n", token);
        printf("Searched locations:\n");
        shell_script_print_search_locations();
    }
    return 1;
}

esp_err_t shell_script_resolve_register_cmd(void)
{
    const esp_console_cmd_t which_command = {
        .command = "which",
        .help = "Resolve a script name or path without executing it",
        .hint = "<name-or-path>",
        .func = &cmd_which,
    };
    return esp_console_cmd_register(&which_command);
}