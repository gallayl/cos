#pragma once

#include "esp_err.h"

#include <stdbool.h>
#include <stddef.h>

/* Path/config unit */
esp_err_t shell_script_path_register_cmd(void);
void shell_script_path_load_config(void);
size_t shell_script_path_count(void);
const char *shell_script_path_get(size_t index);

/* Resolve/which unit */
esp_err_t shell_script_resolve_register_cmd(void);
bool shell_script_is_explicit_token(const char *token);
void shell_script_print_search_locations(void);
esp_err_t shell_script_resolve_command(int argc, char **argv, bool explicit_path, char *resolved, size_t len,
                                       bool *found);