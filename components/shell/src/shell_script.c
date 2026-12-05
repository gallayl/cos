#include "shell_script.h"
#include "shell_script_internal.h"

#include "berry_runtime.h"
#include "filesystem.h"
#include "shell_redirection.h"

#include "esp_console.h"
#include "esp_log.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *const TAG = "shell_script";

#define SCRIPT_DISPATCH_ARGS 16

esp_err_t shell_script_try_exec(int argc, char **argv, bool explicit_path, int *ret, bool *handled)
{
    if (argv == NULL || argv[0] == NULL || ret == NULL || handled == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *handled = false;
    *ret = 1;

    char resolved[VFS_PATH_MAX];
    resolved[0] = '\0';
    bool found = false;
    esp_err_t err = shell_script_resolve_command(argc, argv, explicit_path, resolved, sizeof(resolved), &found);
    if (err != ESP_OK)
    {
        printf("%s: %s\n", argv[0], esp_err_to_name(err));
        if (explicit_path)
        {
            printf("Searched explicit path: %s\n", resolved[0] != '\0' ? resolved : argv[0]);
        }
        else
        {
            printf("Searched locations:\n");
            shell_script_print_search_locations();
        }
        *handled = true;
        return err;
    }

    if (!found)
    {
        if (explicit_path)
        {
            printf("%s: script not found\n", argv[0]);
            printf("Searched explicit path: %s\n", resolved[0] != '\0' ? resolved : argv[0]);
            *handled = true;
            return ESP_ERR_NOT_FOUND;
        }
        return ESP_OK;
    }

    err = berry_runtime_init();
    if (err != ESP_OK)
    {
        printf("%s: Berry initialization failed (%s)\n", argv[0], esp_err_to_name(err));
        *handled = true;
        return err;
    }

    int exit_status = 1;
    err = berry_runtime_run_file(resolved, argc - 1, argv + 1, &exit_status);
    *handled = true;
    if (err == ESP_OK)
    {
        *ret = exit_status;
        return ESP_OK;
    }

    printf("%s: %s\n", argv[0], esp_err_to_name(err));
    *ret = 1;
    return err;
}

static esp_err_t shell_dispatch_command_line(const char *line, int *ret)
{
    esp_err_t err = esp_console_run(line, ret);
    if (err != ESP_ERR_NOT_FOUND)
    {
        return err;
    }

    char *copy = strdup(line);
    if (copy == NULL)
    {
        return ESP_ERR_NO_MEM;
    }

    char *argv[SCRIPT_DISPATCH_ARGS];
    size_t argc = esp_console_split_argv(copy, argv, SCRIPT_DISPATCH_ARGS);
    if (argc == 0)
    {
        free(copy);
        return ESP_ERR_INVALID_ARG;
    }

    bool handled = false;
    err = shell_script_try_exec((int)argc, argv, shell_script_is_explicit_token(argv[0]), ret, &handled);
    free(copy);
    if (!handled)
    {
        return ESP_ERR_NOT_FOUND;
    }

    /*
     * Script execution or a resolver-reported error was handled. Return ESP_OK
     * so callers do not print "Unknown command"; *ret carries status (1 for
     * reported errors).
     */
    (void)err;
    return ESP_OK;
}

#define PIPE_CAPTURE_MAX 8192
#define PIPE_TMP_PREFIX "/flash/.pipe_"

static shell_pipe_capture_fn_t s_pipe_capture_test_hook = NULL;

void shell_script_set_pipe_capture_for_test(shell_pipe_capture_fn_t fn)
{
    s_pipe_capture_test_hook = fn;
}

static esp_err_t pipe_build_temp_path(char *out, size_t len)
{
    static unsigned s_pipe_seq;
    unsigned seq = ++s_pipe_seq;
    unsigned t = (unsigned)time(NULL);
    unsigned salt = (unsigned)((uintptr_t)out ^ (uintptr_t)&s_pipe_seq ^ (t * 2654435761U));
    int n = snprintf(out, len, "%s%04x_%u_%u.tmp", PIPE_TMP_PREFIX, salt & 0xffffU, t, seq);
    if (n < 0 || (size_t)n >= len)
    {
        return ESP_ERR_INVALID_SIZE;
    }
    return ESP_OK;
}

static esp_err_t pipe_capture_lhs_default(const char *lhs, char **out_data, size_t *out_len, int *lhs_ret,
                                          esp_err_t *lhs_err)
{
    *out_data = NULL;
    *out_len = 0;
    if (lhs_ret != NULL)
    {
        *lhs_ret = 0;
    }
    if (lhs_err != NULL)
    {
        *lhs_err = ESP_OK;
    }

    char temp_virtual[VFS_PATH_MAX];
    esp_err_t err = pipe_build_temp_path(temp_virtual, sizeof(temp_virtual));
    if (err != ESP_OK)
    {
        return err;
    }

    shell_redirection_t redir;
    memset(&redir, 0, sizeof(redir));
    redir.type = SHELL_REDIRECT_TRUNCATE;
    snprintf(redir.command, sizeof(redir.command), "%.*s", (int)(sizeof(redir.command) - 1), lhs);
    snprintf(redir.target, sizeof(redir.target), "%.*s", (int)(sizeof(redir.target) - 1), temp_virtual);

    shell_redirect_state_t state;
    err = shell_redirect_begin_quiet(&redir, &state, true);
    if (err != ESP_OK)
    {
        vfs_remove(temp_virtual);
        return err;
    }

    int ret = 0;
    esp_err_t dispatch_err = shell_dispatch_command_line(lhs, &ret);
    fflush(stdout);
    shell_redirect_end(&state);
    if (lhs_ret != NULL)
    {
        *lhs_ret = ret;
    }
    if (lhs_err != NULL)
    {
        *lhs_err = dispatch_err;
    }

    char real_path[VFS_PATH_MAX];
    err = vfs_resolve_path(temp_virtual, real_path, sizeof(real_path));
    if (err != ESP_OK)
    {
        vfs_remove(temp_virtual);
        return err;
    }

    struct stat st;
    if (stat(real_path, &st) != 0)
    {
        vfs_remove(temp_virtual);
        return ESP_FAIL;
    }
    if (st.st_size > PIPE_CAPTURE_MAX)
    {
        vfs_remove(temp_virtual);
        return ESP_ERR_INVALID_SIZE;
    }

    size_t size = (size_t)st.st_size;
    char *buf = (char *)malloc(size + 1);
    if (buf == NULL && size > 0)
    {
        vfs_remove(temp_virtual);
        return ESP_ERR_NO_MEM;
    }
    if (size == 0)
    {
        if (buf == NULL)
        {
            buf = (char *)malloc(1);
            if (buf == NULL)
            {
                vfs_remove(temp_virtual);
                return ESP_ERR_NO_MEM;
            }
        }
        buf[0] = '\0';
        vfs_remove(temp_virtual);
        *out_data = buf;
        *out_len = 0;
        return ESP_OK;
    }

    int fd = open(real_path, O_RDONLY);
    if (fd < 0)
    {
        free(buf);
        vfs_remove(temp_virtual);
        return ESP_FAIL;
    }
    size_t total = 0;
    while (total < size)
    {
        ssize_t n = read(fd, buf + total, size - total);
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            close(fd);
            free(buf);
            vfs_remove(temp_virtual);
            return ESP_FAIL;
        }
        if (n == 0)
        {
            break;
        }
        total += (size_t)n;
    }
    close(fd);
    buf[total] = '\0';
    vfs_remove(temp_virtual);
    *out_data = buf;
    *out_len = total;
    return ESP_OK;
}

static esp_err_t pipe_capture_lhs(const char *lhs, char **out_data, size_t *out_len, int *lhs_ret, esp_err_t *lhs_err)
{
    if (s_pipe_capture_test_hook != NULL)
    {
        return s_pipe_capture_test_hook(lhs, out_data, out_len, lhs_ret, lhs_err);
    }
    return pipe_capture_lhs_default(lhs, out_data, out_len, lhs_ret, lhs_err);
}

static esp_err_t shell_execute_pipeline_v1(const char *lhs, const char *rhs, int *ret)
{
    char *captured = NULL;
    size_t captured_len = 0;
    int lhs_ret = 0;
    esp_err_t lhs_err = ESP_OK;
    esp_err_t err = pipe_capture_lhs(lhs, &captured, &captured_len, &lhs_ret, &lhs_err);
    if (err != ESP_OK)
    {
        if (err == ESP_ERR_INVALID_SIZE)
        {
            printf("pipes: input too large (max %d bytes)\n", PIPE_CAPTURE_MAX);
        }
        else
        {
            printf("pipes: capture failed (%s)\n", esp_err_to_name(err));
        }
        *ret = 1;
        return ESP_OK;
    }

    if (lhs_err != ESP_OK)
    {
        free(captured);
        if (lhs_err == ESP_ERR_NOT_FOUND)
        {
            printf("Unknown command: %s\n", lhs);
        }
        else
        {
            printf("pipes: lhs failed (%s)\n", esp_err_to_name(lhs_err));
        }
        *ret = lhs_ret != 0 ? lhs_ret : 1;
        if (lhs_err == ESP_ERR_NOT_FOUND)
        {
            *ret = 127;
        }
        return ESP_OK;
    }

    (void)captured_len;

    char *rhs_copy = strdup(rhs);
    if (rhs_copy == NULL)
    {
        free(captured);
        printf("pipes: capture failed (%s)\n", esp_err_to_name(ESP_ERR_NO_MEM));
        *ret = 1;
        return ESP_OK;
    }

    char *argv[SCRIPT_DISPATCH_ARGS];
    size_t argc = esp_console_split_argv(rhs_copy, argv, SCRIPT_DISPATCH_ARGS);
    if (argc == 0)
    {
        free(rhs_copy);
        free(captured);
        printf("pipes: invalid syntax\n");
        *ret = 1;
        return ESP_OK;
    }

    bool explicit_path = shell_script_is_explicit_token(argv[0]);
    char resolved[VFS_PATH_MAX];
    bool found = false;
    err = shell_script_resolve_command((int)argc, argv, explicit_path, resolved, sizeof(resolved), &found);
    if (err != ESP_OK || !found)
    {
        free(rhs_copy);
        free(captured);
        if (explicit_path && (err == ESP_OK) && !found)
        {
            printf("%s: script not found\n", argv[0]);
        }
        else
        {
            printf("pipes: unsupported consumer (Berry scripts only)\n");
        }
        *ret = 1;
        return ESP_OK;
    }

    err = berry_runtime_init();
    if (err != ESP_OK)
    {
        free(rhs_copy);
        free(captured);
        printf("pipes: consumer failed (%s)\n", esp_err_to_name(err));
        *ret = 1;
        return ESP_OK;
    }

    berry_runtime_set_piped_stdin(captured);
    int exit_status = 1;
    err = berry_runtime_run_file(resolved, (int)argc - 1, argv + 1, &exit_status);
    berry_runtime_clear_piped_stdin();
    free(rhs_copy);
    free(captured);

    if (err != ESP_OK)
    {
        *ret = 1;
        return ESP_OK;
    }
    *ret = exit_status;
    return ESP_OK;
}

esp_err_t shell_dispatch_expanded_line(const char *line, int *ret)
{
    if (line == NULL || ret == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    *ret = 0;

    shell_pipeline_info_t pipeline;
    esp_err_t pipe_err = shell_parse_pipeline(line, &pipeline);
    if (pipe_err != ESP_OK)
    {
        printf("pipes: parse failed (%s)\n", esp_err_to_name(pipe_err));
        *ret = 1;
        return ESP_OK;
    }
    if (pipeline.status == SHELL_PIPELINE_INVALID)
    {
        printf("pipes: invalid syntax\n");
        *ret = 1;
        return ESP_OK;
    }
    if (pipeline.status == SHELL_PIPELINE_UNSUPPORTED)
    {
        if (pipeline.segment_count == 2 && !shell_pipeline_has_redirection_combo(line))
        {
            char lhs[SHELL_REDIRECT_CMD_MAX];
            char rhs[SHELL_REDIRECT_CMD_MAX];
            esp_err_t split_err = shell_pipeline_split_two(line, lhs, sizeof(lhs), rhs, sizeof(rhs));
            if (split_err == ESP_OK)
            {
                return shell_execute_pipeline_v1(lhs, rhs, ret);
            }
            if (split_err == ESP_ERR_INVALID_SIZE)
            {
                printf("pipes: command is too long\n");
                *ret = 1;
                return ESP_OK;
            }
        }
        printf("pipes: not supported yet\n");
        *ret = 1;
        return ESP_OK;
    }

    shell_redirection_t redir;
    esp_err_t parse_err = shell_parse_redirection(line, &redir);
    if (parse_err != ESP_OK)
    {
        if (parse_err == ESP_ERR_INVALID_ARG)
        {
            printf("redirection: invalid or unsupported syntax\n");
        }
        else if (parse_err == ESP_ERR_INVALID_SIZE)
        {
            printf("redirection: command or target is too long\n");
        }
        else
        {
            printf("redirection: parse failed (%s)\n", esp_err_to_name(parse_err));
        }
        *ret = 1;
        return ESP_OK;
    }

    if (redir.type == SHELL_REDIRECT_NONE)
    {
        return shell_dispatch_command_line(line, ret);
    }

    shell_redirect_state_t redirect_state;
    esp_err_t redirect_err = shell_redirect_begin(&redir, &redirect_state);
    if (redirect_err != ESP_OK)
    {
        printf("redirection: cannot redirect stdout to '%s': %s\n", redir.target, esp_err_to_name(redirect_err));
        *ret = 1;
        return ESP_OK;
    }

    esp_err_t err = shell_dispatch_command_line(redir.command, ret);
    fflush(stdout);
    shell_redirect_end(&redirect_state);

    if (err != ESP_OK)
    {
        /* Infrastructure or unknown-command errors were not printed while redirected. */
        if (err == ESP_ERR_NOT_FOUND)
        {
            printf("Unknown command: %s\n", redir.command);
            *ret = 1;
        }
        else if (err == ESP_ERR_INVALID_ARG)
        {
            *ret = (*ret != 0) ? *ret : 1;
        }
        else
        {
            printf("redirection: command dispatch failed (%s)\n", esp_err_to_name(err));
            *ret = 1;
        }
        return ESP_OK;
    }

    return ESP_OK;
}

esp_err_t shell_script_init(void)
{
    esp_err_t err = shell_script_path_register_cmd();
    if (err != ESP_OK)
    {
        return err;
    }

    err = shell_script_resolve_register_cmd();
    if (err != ESP_OK)
    {
        return err;
    }

    shell_script_path_load_config();
    ESP_LOGI(TAG, "Script path ready (%u configured director%s)", (unsigned)shell_script_path_count(),
             shell_script_path_count() == 1 ? "y" : "ies");
    return ESP_OK;
}