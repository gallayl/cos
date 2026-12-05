idf_component_register(
    SRCS "src/shell.c"
         "src/shell_alias.c"
         "src/shell_script.c"
         "src/shell_script_path.c"
         "src/shell_script_resolve.c"
         "src/shell_redirection.c"
         "src/shell_input.c"
         "src/shell_keyparse.c"
         "src/shell_completion.c"
         "src/shell_fs_cmds.c"
         "src/shell_sd_cmds.c"
         "src/shell_info_cmds.c"
         "src/shell_berry_cmd.c"
         "src/shell_services_cmd.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src"
    REQUIRES berry_lang filesystem network console esp_driver_uart freertos system service_diagnostics http_server websocket wifi bluetooth time_sync
)
