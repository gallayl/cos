cmake_minimum_required(VERSION 3.16)
project(cos_tests C CXX)

enable_testing()

include(FetchContent)
FetchContent_Declare(
    unity
    GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
    GIT_TAG v2.6.0
)
FetchContent_MakeAvailable(unity)

set(COMPONENT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

# --- Berry VM for host tests (pinned, real VM) ---
set(BERRY_REVISION "65fce31732a9bdb91cb42cfc86e2b40f16c57514")
set(COS_BERRY_SOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/berry-source")
if(NOT EXISTS "${COS_BERRY_SOURCE_DIR}/src/berry.h")
    execute_process(
        COMMAND git clone https://github.com/berry-lang/berry.git "${COS_BERRY_SOURCE_DIR}"
        RESULT_VARIABLE BERRY_CLONE_RESULT
        ERROR_VARIABLE BERRY_CLONE_ERROR
    )
    if(NOT BERRY_CLONE_RESULT EQUAL 0)
        message(FATAL_ERROR "Failed to fetch Berry source: ${BERRY_CLONE_ERROR}")
    endif()
endif()
execute_process(
    COMMAND git -C "${COS_BERRY_SOURCE_DIR}" checkout --detach "${BERRY_REVISION}"
    RESULT_VARIABLE BERRY_CHECKOUT_RESULT
    ERROR_VARIABLE BERRY_CHECKOUT_ERROR
)
if(NOT BERRY_CHECKOUT_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to check out Berry ${BERRY_REVISION}: ${BERRY_CHECKOUT_ERROR}")
endif()
# COS patch: avoid strict-aliasing UB/error in pinned upstream be_byteslib.c (m_getfloat).
set(_cos_be_byteslib "${COS_BERRY_SOURCE_DIR}/src/be_byteslib.c")
if(EXISTS "${_cos_be_byteslib}")
    file(READ "${_cos_be_byteslib}" _cos_be_byteslib_content)
    string(REPLACE "            ret_f = *(float*) &ret_i;"
                   "            union { uint32_t u; float f; } _cos_u; _cos_u.u = (uint32_t)ret_i; ret_f = _cos_u.f;"
                   _cos_be_byteslib_patched "${_cos_be_byteslib_content}")
    if(NOT _cos_be_byteslib_patched STREQUAL _cos_be_byteslib_content)
        file(WRITE "${_cos_be_byteslib}" "${_cos_be_byteslib_patched}")
    endif()
endif()
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(BERRY_GENERATE_DIR "${COS_BERRY_SOURCE_DIR}/generate")
file(MAKE_DIRECTORY "${BERRY_GENERATE_DIR}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${COS_BERRY_SOURCE_DIR}/tools/coc/coc"
        -o "${BERRY_GENERATE_DIR}"
        "${COS_BERRY_SOURCE_DIR}/src"
        "${COS_BERRY_SOURCE_DIR}/default"
        -c "${COMPONENT_DIR}/components/berry_lang/src/berry_conf.h"
    WORKING_DIRECTORY "${COS_BERRY_SOURCE_DIR}"
    RESULT_VARIABLE BERRY_COC_RESULT
    ERROR_VARIABLE BERRY_COC_ERROR
)
if(NOT BERRY_COC_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to generate Berry constant tables: ${BERRY_COC_ERROR}")
endif()
file(GLOB BERRY_CORE_SOURCES "${COS_BERRY_SOURCE_DIR}/src/*.c")
add_library(berry_vm STATIC
    ${BERRY_CORE_SOURCES}
    ${COMPONENT_DIR}/components/berry_lang/src/be_port.c
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks/berry_host_stubs.c
)
target_include_directories(berry_vm PUBLIC
    ${COMPONENT_DIR}/components/berry_lang/src
    ${COS_BERRY_SOURCE_DIR}/src
    ${COS_BERRY_SOURCE_DIR}/default
    ${COS_BERRY_SOURCE_DIR}/generate
)
target_compile_definitions(berry_vm PUBLIC BE_TEST_HOST=1)
if(MSVC)
    target_compile_options(berry_vm PRIVATE /wd4244 /wd4267)
else()
    target_compile_options(berry_vm PRIVATE -ffunction-sections -fdata-sections -Wno-unused-function)
endif()

add_library(mock_esp STATIC
    mocks/mock_nvs.c
    mocks/mock_display.c
    mocks/mock_filesystem.c
    mocks/mock_console.c
    mocks/mock_ledc.c
    mocks/mock_light_sensor.c
    mocks/mock_esp_timer.c
    mocks/mock_esp_wifi.c
    mocks/mock_esp_event.c
    mocks/mock_esp_netif.c
    mocks/mock_freertos.c
    mocks/mock_i2c.c
    mocks/mock_sntp.c
    mocks/mock_system.c
    mocks/mock_httpd.c
    mocks/mock_mbedtls.c
    mocks/mock_uart.c
    mocks/mock_bluetooth.c
    mocks/mock_text_console.c
    mocks/mock_network.c
    mocks/mock_berry.c
    mocks/mock_service_inspection_components.c
)
target_include_directories(mock_esp PUBLIC
    mocks
    ${COMPONENT_DIR}/components/display/include
    ${COMPONENT_DIR}/components/calibration/include
    ${COMPONENT_DIR}/components/calibration/src
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/rgb_led/include
    ${COMPONENT_DIR}/components/light_sensor/include
    ${COMPONENT_DIR}/components/brightness/include
    ${COMPONENT_DIR}/components/wifi/include
    ${COMPONENT_DIR}/components/network/include
    ${COMPONENT_DIR}/components/bluetooth/include
    ${COMPONENT_DIR}/components/bluetooth/src
    ${COMPONENT_DIR}/components/input/include
    ${COMPONENT_DIR}/components/i2c_bus/include
    ${COMPONENT_DIR}/components/time_sync/include
    ${COMPONENT_DIR}/components/system/include
    ${COMPONENT_DIR}/components/http_server/include
    ${COMPONENT_DIR}/components/websocket/include
    ${COMPONENT_DIR}/components/text_console/include
    ${COMPONENT_DIR}/components/berry_lang/include
)

add_library(vfs_path STATIC
    ${COMPONENT_DIR}/components/filesystem/src/vfs_path.c
)
target_include_directories(vfs_path PUBLIC
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/filesystem/src
    mocks
)

add_library(calibration_storage STATIC
    ${COMPONENT_DIR}/components/calibration/src/calibration_storage.c
)
target_include_directories(calibration_storage PUBLIC
    ${COMPONENT_DIR}/components/calibration/src
    ${COMPONENT_DIR}/components/display/include
    mocks
)
target_link_libraries(calibration_storage PRIVATE mock_esp)

add_library(calibration_logic STATIC
    ${COMPONENT_DIR}/components/calibration/src/calibration.c
    ${COMPONENT_DIR}/components/calibration/src/calibration_cmd.c
)
target_include_directories(calibration_logic PUBLIC
    ${COMPONENT_DIR}/components/calibration/include
    ${COMPONENT_DIR}/components/calibration/src
    ${COMPONENT_DIR}/components/display/include
    mocks
)
target_link_libraries(calibration_logic PRIVATE mock_esp calibration_storage)

# --- Library: system_logic ---
add_library(system_logic STATIC
    ${COMPONENT_DIR}/components/system/src/system.c
    ${COMPONENT_DIR}/components/system/src/system_cmd.c
)
target_include_directories(system_logic PUBLIC
    ${COMPONENT_DIR}/components/system/include
    ${COMPONENT_DIR}/components/filesystem/include
    mocks
)
target_link_libraries(system_logic PRIVATE mock_esp)

# --- Library: service_diagnostics ---
add_library(service_diagnostics_logic STATIC
    ${COMPONENT_DIR}/components/service_diagnostics/src/service_diagnostics.c
)
target_include_directories(service_diagnostics_logic PUBLIC
    ${COMPONENT_DIR}/components/service_diagnostics/include
    ${COMPONENT_DIR}/components/system/include
    ${COMPONENT_DIR}/components/berry_lang/include
    ${COMPONENT_DIR}/components/network/include
    ${COMPONENT_DIR}/components/wifi/include
    ${COMPONENT_DIR}/components/bluetooth/include
    ${COMPONENT_DIR}/components/text_console/include
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/input/include
    ${COMPONENT_DIR}/components/http_server/include
    ${COMPONENT_DIR}/components/websocket/include
    ${COMPONENT_DIR}/components/time_sync/include
    mocks
)
target_link_libraries(service_diagnostics_logic PRIVATE mock_esp)

# --- Library: shell_logic ---
add_library(shell_logic STATIC
    ${COMPONENT_DIR}/components/shell/src/shell.c
    ${COMPONENT_DIR}/components/shell/src/shell_alias.c
    ${COMPONENT_DIR}/components/shell/src/shell_script.c
    ${COMPONENT_DIR}/components/shell/src/shell_script_path.c
    ${COMPONENT_DIR}/components/shell/src/shell_script_resolve.c
    ${COMPONENT_DIR}/components/shell/src/shell_redirection.c
    ${COMPONENT_DIR}/components/shell/src/shell_keyparse.c
    ${COMPONENT_DIR}/components/shell/src/shell_fs_cmds.c
    ${COMPONENT_DIR}/components/shell/src/shell_completion.c
    ${COMPONENT_DIR}/components/shell/src/shell_sd_cmds.c
    ${COMPONENT_DIR}/components/shell/src/shell_info_cmds.c
    ${COMPONENT_DIR}/components/shell/src/shell_berry_cmd.c
    ${COMPONENT_DIR}/components/shell/src/shell_services_cmd.c
    mocks/mock_shell_input.c
)
target_include_directories(shell_logic PUBLIC
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/shell/src
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/berry_lang/include
    ${COMPONENT_DIR}/components/system/include
    ${COMPONENT_DIR}/components/network/include
    mocks
)
target_link_libraries(shell_logic PRIVATE mock_esp system_logic vfs_path service_diagnostics_logic)

# --- Test: calibration_storage ---
add_executable(test_calibration_storage test_calibration_storage.c)
target_include_directories(test_calibration_storage PRIVATE
    mocks
    ${COMPONENT_DIR}/components/display/include
    ${COMPONENT_DIR}/components/calibration/src
)
target_link_libraries(test_calibration_storage PRIVATE unity calibration_storage mock_esp)
add_test(NAME test_calibration_storage COMMAND test_calibration_storage)

# --- Test: calibration (orchestration) ---
add_executable(test_calibration test_calibration.c)
target_include_directories(test_calibration PRIVATE
    mocks
    ${COMPONENT_DIR}/components/display/include
    ${COMPONENT_DIR}/components/calibration/include
    ${COMPONENT_DIR}/components/calibration/src
)
target_link_libraries(test_calibration PRIVATE unity calibration_logic calibration_storage mock_esp)
add_test(NAME test_calibration COMMAND test_calibration)

# --- Test: vfs_path ---
add_executable(test_vfs_path test_vfs_path.c)
target_include_directories(test_vfs_path PRIVATE
    mocks
    ${COMPONENT_DIR}/components/filesystem/include
)
target_link_libraries(test_vfs_path PRIVATE unity vfs_path mock_esp)
add_test(NAME test_vfs_path COMMAND test_vfs_path)

# --- Test: vfs (contract tests with seam/mocked backend) ---
add_executable(test_vfs test_vfs.c)
target_include_directories(test_vfs PRIVATE
    mocks
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/filesystem/src
)
target_link_libraries(test_vfs PRIVATE unity mock_esp)
add_test(NAME test_vfs COMMAND test_vfs)

# --- Test: shell ---
add_executable(test_shell test_shell.c)
target_include_directories(test_shell PRIVATE
    mocks
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/shell/include
)
target_link_libraries(test_shell PRIVATE unity shell_logic mock_esp)
add_test(NAME test_shell COMMAND test_shell)

# --- Test: shell Berry command ---
add_executable(test_shell_berry test_shell_berry.c)
target_include_directories(test_shell_berry PRIVATE
    mocks
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/berry_lang/include
)
target_link_libraries(test_shell_berry PRIVATE unity shell_logic mock_esp)
add_test(NAME test_shell_berry COMMAND test_shell_berry)

# --- Test: shell script resolver (R9) ---
add_executable(test_shell_script test_shell_script.c)
target_include_directories(test_shell_script PRIVATE
    mocks
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/shell/src
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/berry_lang/include
)
target_link_libraries(test_shell_script PRIVATE unity shell_logic mock_esp)
add_test(NAME test_shell_script COMMAND test_shell_script)

# --- Test: Berry source buffer ownership ---
add_executable(test_berry_source_buffer test_berry_source_buffer.cpp)
target_include_directories(test_berry_source_buffer PRIVATE
    ${COMPONENT_DIR}/components/berry_lang/src
)
target_link_libraries(test_berry_source_buffer PRIVATE unity)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(test_berry_source_buffer PRIVATE -static-libgcc -static-libstdc++)
endif()
add_test(NAME test_berry_source_buffer COMMAND test_berry_source_buffer)

# --- Test: Berry bytecode cache path/freshness logic (R15) ---
add_executable(test_berry_bytecode_cache test_berry_bytecode_cache.cpp)
target_include_directories(test_berry_bytecode_cache PRIVATE
    ${COMPONENT_DIR}/components/berry_lang/src
)
target_link_libraries(test_berry_bytecode_cache PRIVATE unity)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(test_berry_bytecode_cache PRIVATE -static-libgcc -static-libstdc++)
endif()
add_test(NAME test_berry_bytecode_cache COMMAND test_berry_bytecode_cache)

# --- Test: text console commands ---
add_executable(test_text_console_cmd
    test_text_console_cmd.c
    ${COMPONENT_DIR}/components/text_console/src/text_console_cmd.c
)
target_include_directories(test_text_console_cmd PRIVATE
    mocks
    ${COMPONENT_DIR}/components/text_console/include
)
target_link_libraries(test_text_console_cmd PRIVATE unity mock_esp)
add_test(NAME test_text_console_cmd COMMAND test_text_console_cmd)

# --- Test: UI primitives ---
add_executable(test_ui test_ui.cpp
    ${COMPONENT_DIR}/components/ui/src/ui.cpp
)
target_include_directories(test_ui PRIVATE
    mocks
    ${COMPONENT_DIR}/components/display/include
    ${COMPONENT_DIR}/components/ui/include
)
target_link_libraries(test_ui PRIVATE unity mock_esp)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_link_options(test_ui PRIVATE -static-libgcc -static-libstdc++)
endif()
add_test(NAME test_ui COMMAND test_ui)

# --- Library: rgb_led_logic ---
add_library(rgb_led_logic STATIC
    ${COMPONENT_DIR}/components/rgb_led/src/rgb_led.c
    ${COMPONENT_DIR}/components/rgb_led/src/rgb_led_cmd.c
)
target_include_directories(rgb_led_logic PUBLIC
    ${COMPONENT_DIR}/components/rgb_led/include
    ${COMPONENT_DIR}/components/rgb_led/src
    mocks
)
target_link_libraries(rgb_led_logic PRIVATE mock_esp)

# --- Test: rgb_led ---
add_executable(test_rgb_led test_rgb_led.c)
target_include_directories(test_rgb_led PRIVATE
    mocks
    ${COMPONENT_DIR}/components/rgb_led/include
)
target_link_libraries(test_rgb_led PRIVATE unity rgb_led_logic mock_esp)
add_test(NAME test_rgb_led COMMAND test_rgb_led)

# --- Library: brightness_logic ---
add_library(brightness_logic STATIC
    ${COMPONENT_DIR}/components/brightness/src/brightness.c
    ${COMPONENT_DIR}/components/brightness/src/brightness_cmd.c
)
target_include_directories(brightness_logic PUBLIC
    ${COMPONENT_DIR}/components/brightness/include
    ${COMPONENT_DIR}/components/brightness/src
    ${COMPONENT_DIR}/components/display/include
    ${COMPONENT_DIR}/components/light_sensor/include
    ${COMPONENT_DIR}/components/calibration/include
    ${COMPONENT_DIR}/components/text_console/include
    mocks
)
target_link_libraries(brightness_logic PRIVATE mock_esp)

# --- Test: brightness ---
add_executable(test_brightness test_brightness.c)
target_include_directories(test_brightness PRIVATE
    mocks
    ${COMPONENT_DIR}/components/brightness/include
    ${COMPONENT_DIR}/components/display/include
    ${COMPONENT_DIR}/components/light_sensor/include
    ${COMPONENT_DIR}/components/calibration/include
)
target_link_libraries(test_brightness PRIVATE unity brightness_logic calibration_logic calibration_storage mock_esp)
add_test(NAME test_brightness COMMAND test_brightness)

# --- Library: wifi_logic ---
add_library(wifi_logic STATIC
    ${COMPONENT_DIR}/components/wifi/src/wifi.c
    ${COMPONENT_DIR}/components/wifi/src/wifi_cmd.c
)
target_include_directories(wifi_logic PUBLIC
    ${COMPONENT_DIR}/components/wifi/include
    ${COMPONENT_DIR}/components/network/include
    ${COMPONENT_DIR}/components/wifi/src
    mocks
)
target_link_libraries(wifi_logic PRIVATE mock_esp)

# --- Test: wifi ---
add_executable(test_wifi test_wifi.c)
target_include_directories(test_wifi PRIVATE
    mocks
    ${COMPONENT_DIR}/components/wifi/include
)
target_link_libraries(test_wifi PRIVATE unity wifi_logic mock_esp)
add_test(NAME test_wifi COMMAND test_wifi)

# --- Library: i2c_bus_logic ---
add_library(i2c_bus_logic STATIC
    ${COMPONENT_DIR}/components/i2c_bus/src/i2c_bus.c
    ${COMPONENT_DIR}/components/i2c_bus/src/i2c_bus_cmd.c
)
target_include_directories(i2c_bus_logic PUBLIC
    ${COMPONENT_DIR}/components/i2c_bus/include
    ${COMPONENT_DIR}/components/i2c_bus/src
    mocks
)
target_link_libraries(i2c_bus_logic PRIVATE mock_esp)

# --- Test: i2c_bus ---
add_executable(test_i2c_bus test_i2c_bus.c)
target_include_directories(test_i2c_bus PRIVATE
    mocks
    ${COMPONENT_DIR}/components/i2c_bus/include
)
target_link_libraries(test_i2c_bus PRIVATE unity i2c_bus_logic mock_esp)
add_test(NAME test_i2c_bus COMMAND test_i2c_bus)

# --- Library: time_sync_logic ---
add_library(time_sync_logic STATIC
    ${COMPONENT_DIR}/components/time_sync/src/time_sync.c
)
target_include_directories(time_sync_logic PUBLIC
    ${COMPONENT_DIR}/components/time_sync/include
    mocks
)
target_link_libraries(time_sync_logic PRIVATE mock_esp)

# --- Test: time_sync ---
add_executable(test_time_sync test_time_sync.c)
target_include_directories(test_time_sync PRIVATE
    mocks
    ${COMPONENT_DIR}/components/time_sync/include
)
target_link_libraries(test_time_sync PRIVATE unity time_sync_logic mock_esp)
add_test(NAME test_time_sync COMMAND test_time_sync)

# --- Test: system ---
add_executable(test_system test_system.c)
target_include_directories(test_system PRIVATE
    mocks
    ${COMPONENT_DIR}/components/system/include
)
target_link_libraries(test_system PRIVATE unity system_logic mock_esp)
add_test(NAME test_system COMMAND test_system)

# --- Library: http_mime ---
add_library(http_mime STATIC
    ${COMPONENT_DIR}/components/http_server/src/http_mime.c
)
target_include_directories(http_mime PUBLIC
    ${COMPONENT_DIR}/components/http_server/include
    ${COMPONENT_DIR}/components/http_server/src
    mocks
)

# --- Library: http_path (sanitize path only) ---
add_library(http_path STATIC
    ${COMPONENT_DIR}/components/http_server/src/http_path.c
)
target_include_directories(http_path PUBLIC
    ${COMPONENT_DIR}/components/http_server/include
    mocks
)

# --- Library: http_auth_logic ---
add_library(http_auth_logic STATIC
    ${COMPONENT_DIR}/components/http_server/src/http_auth.c
)
target_include_directories(http_auth_logic PUBLIC
    ${COMPONENT_DIR}/components/http_server/include
    ${COMPONENT_DIR}/components/http_server/src
    mocks
)
target_link_libraries(http_auth_logic PRIVATE mock_esp)

# --- Test: http_mime ---
add_executable(test_http_mime test_http_mime.c)
target_include_directories(test_http_mime PRIVATE
    mocks
    ${COMPONENT_DIR}/components/http_server/include
)
target_link_libraries(test_http_mime PRIVATE unity http_mime mock_esp)
add_test(NAME test_http_mime COMMAND test_http_mime)

# --- Test: http_upload ---
add_executable(test_http_upload test_http_upload.c)
target_include_directories(test_http_upload PRIVATE
    mocks
    ${COMPONENT_DIR}/components/http_server/include
)
target_link_libraries(test_http_upload PRIVATE unity http_path mock_esp)
add_test(NAME test_http_upload COMMAND test_http_upload)

# --- Test: http_auth ---
add_executable(test_http_auth test_http_auth.c)
target_include_directories(test_http_auth PRIVATE
    mocks
    ${COMPONENT_DIR}/components/http_server/include
)
target_link_libraries(test_http_auth PRIVATE unity http_auth_logic mock_esp)
add_test(NAME test_http_auth COMMAND test_http_auth)

# --- Test: http_multipart (includes .c directly to test static helpers) ---
add_executable(test_http_multipart test_http_multipart.c)
target_include_directories(test_http_multipart PRIVATE
    mocks
    ${COMPONENT_DIR}/components/http_server/include
    ${COMPONENT_DIR}/components/http_server/src
)
target_link_libraries(test_http_multipart PRIVATE unity mock_esp)
add_test(NAME test_http_multipart COMMAND test_http_multipart)

# --- Library/Test: http_static route helper ---
add_library(http_static_logic STATIC
    ${COMPONENT_DIR}/components/http_server/src/http_static.c
)
target_include_directories(http_static_logic PUBLIC
    ${COMPONENT_DIR}/components/http_server/include
    ${COMPONENT_DIR}/components/http_server/src
    mocks
)
target_link_libraries(http_static_logic PRIVATE mock_esp http_mime vfs_path)

add_executable(test_http_static test_http_static.c)
target_include_directories(test_http_static PRIVATE
    mocks
    ${COMPONENT_DIR}/components/http_server/include
)
target_link_libraries(test_http_static PRIVATE unity http_static_logic http_mime vfs_path mock_esp)
add_test(NAME test_http_static COMMAND test_http_static)

# --- Library: text_buffer (pure C, no ESP-IDF deps) ---
add_library(text_buffer STATIC
    ${COMPONENT_DIR}/components/text_console/src/text_buffer.c
)
target_include_directories(text_buffer PUBLIC
    ${COMPONENT_DIR}/components/text_console/src
)

# --- Test: text_buffer ---
add_executable(test_text_buffer test_text_buffer.c)
target_include_directories(test_text_buffer PRIVATE
    ${COMPONENT_DIR}/components/text_console/src
)
target_link_libraries(test_text_buffer PRIVATE unity text_buffer)
add_test(NAME test_text_buffer COMMAND test_text_buffer)

# --- Test: shell_input (includes .c directly to test static functions) ---
add_library(shell_input_deps STATIC
    mocks/mock_freertos_extra.c
    ${COMPONENT_DIR}/components/shell/src/shell_alias.c
    ${COMPONENT_DIR}/components/shell/src/shell_keyparse.c
)
target_include_directories(shell_input_deps PUBLIC
    mocks
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/shell/src
)
target_link_libraries(shell_input_deps PRIVATE mock_esp)

add_executable(test_shell_input test_shell_input.c)
target_include_directories(test_shell_input PRIVATE
    mocks
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/shell/src
)
target_link_libraries(test_shell_input PRIVATE unity shell_input_deps mock_esp)
add_test(NAME test_shell_input COMMAND test_shell_input)

# --- Library: bluetooth_hid_logic ---
add_library(bluetooth_hid_logic STATIC
    ${COMPONENT_DIR}/components/bluetooth/src/bluetooth_hid.c
)
target_include_directories(bluetooth_hid_logic PUBLIC
    ${COMPONENT_DIR}/components/bluetooth/include
    ${COMPONENT_DIR}/components/bluetooth/src
    ${COMPONENT_DIR}/components/input/include
    mocks
)

# --- Test: bluetooth_hid ---
add_executable(test_bluetooth_hid test_bluetooth_hid.c)
target_include_directories(test_bluetooth_hid PRIVATE
    mocks
    ${COMPONENT_DIR}/components/bluetooth/include
    ${COMPONENT_DIR}/components/bluetooth/src
)
target_link_libraries(test_bluetooth_hid PRIVATE unity bluetooth_hid_logic mock_esp)
add_test(NAME test_bluetooth_hid COMMAND test_bluetooth_hid)

# --- Library: keyboard_router_logic ---
add_library(keyboard_router_logic STATIC
    ${COMPONENT_DIR}/components/input/src/keyboard_router.c
)
target_include_directories(keyboard_router_logic PUBLIC
    ${COMPONENT_DIR}/components/input/include
)

# --- Test: keyboard_router ---
add_executable(test_keyboard_router test_keyboard_router.c)
target_include_directories(test_keyboard_router PRIVATE
    ${COMPONENT_DIR}/components/input/include
)
target_link_libraries(test_keyboard_router PRIVATE unity keyboard_router_logic)
add_test(NAME test_keyboard_router COMMAND test_keyboard_router)

# --- Library: boot_profile_logic ---
add_library(boot_profile_logic STATIC
    ${COMPONENT_DIR}/components/boot_profile/src/boot_profile.c
    ${COMPONENT_DIR}/components/boot_profile/src/boot_profile_cmd.c
)
target_include_directories(boot_profile_logic PUBLIC
    ${COMPONENT_DIR}/components/boot_profile/include
    mocks
)
target_link_libraries(boot_profile_logic PRIVATE mock_esp)

# --- Library: bluetooth_cmd_logic ---
add_library(bluetooth_cmd_logic STATIC
    ${COMPONENT_DIR}/components/bluetooth/src/bluetooth_cmd.c
)
target_include_directories(bluetooth_cmd_logic PUBLIC
    ${COMPONENT_DIR}/components/bluetooth/include
    ${COMPONENT_DIR}/components/boot_profile/include
    mocks
)
target_link_libraries(bluetooth_cmd_logic PRIVATE boot_profile_logic mock_esp)

# --- Test: bluetooth_cmd ---
add_executable(test_bluetooth_cmd test_bluetooth_cmd.c)
target_include_directories(test_bluetooth_cmd PRIVATE
    mocks
    ${COMPONENT_DIR}/components/bluetooth/include
)
target_link_libraries(test_bluetooth_cmd PRIVATE unity bluetooth_cmd_logic boot_profile_logic mock_esp)
add_test(NAME test_bluetooth_cmd COMMAND test_bluetooth_cmd)

# --- Library: network_url ---
add_library(network_url STATIC
    ${COMPONENT_DIR}/components/network/src/network_url.c
)
target_include_directories(network_url PUBLIC
    ${COMPONENT_DIR}/components/network/include
    mocks
)

# --- Test: network_url ---
add_executable(test_network_url test_network_url.c)
target_include_directories(test_network_url PRIVATE
    mocks
    ${COMPONENT_DIR}/components/network/include
)
target_link_libraries(test_network_url PRIVATE unity network_url)
add_test(NAME test_network_url COMMAND test_network_url)

# --- Library: service_lifecycle ---
add_library(service_lifecycle_logic STATIC
    ${COMPONENT_DIR}/components/service_lifecycle/src/service_lifecycle.c
)
target_include_directories(service_lifecycle_logic PUBLIC
    ${COMPONENT_DIR}/components/service_lifecycle/include
    mocks
)

# --- Test: boot_profile ---
add_executable(test_boot_profile test_boot_profile.c)
target_include_directories(test_boot_profile PRIVATE
    mocks
    ${COMPONENT_DIR}/components/boot_profile/include
)
target_link_libraries(test_boot_profile PRIVATE unity boot_profile_logic mock_esp)
add_test(NAME test_boot_profile COMMAND test_boot_profile)

# --- Test: service_lifecycle ---
add_executable(test_service_lifecycle test_service_lifecycle.c)
target_include_directories(test_service_lifecycle PRIVATE
    mocks
    ${COMPONENT_DIR}/components/service_lifecycle/include
)
target_link_libraries(test_service_lifecycle PRIVATE unity service_lifecycle_logic)
add_test(NAME test_service_lifecycle COMMAND test_service_lifecycle)

# --- Test: service_diagnostics ---
add_executable(test_service_diagnostics test_service_diagnostics.c)
target_include_directories(test_service_diagnostics PRIVATE
    mocks
    ${COMPONENT_DIR}/components/service_diagnostics/include
)
target_link_libraries(test_service_diagnostics PRIVATE unity service_diagnostics_logic system_logic mock_esp)
add_test(NAME test_service_diagnostics COMMAND test_service_diagnostics)

# --- Test: shell services command ---
add_executable(test_shell_services test_shell_services.c)
target_include_directories(test_shell_services PRIVATE
    mocks
    ${COMPONENT_DIR}/components/shell/include
    ${COMPONENT_DIR}/components/service_diagnostics/include
)
target_link_libraries(test_shell_services PRIVATE unity shell_logic service_diagnostics_logic mock_esp)
add_test(NAME test_shell_services COMMAND test_shell_services)

# --- Test: berry_http_logic (R24 host-testable routing/parsing helpers) ---
add_executable(test_berry_http_logic test_berry_http_logic.cpp)
target_include_directories(test_berry_http_logic PRIVATE
    ${COMPONENT_DIR}/components/berry_lang/src
)
target_link_libraries(test_berry_http_logic PRIVATE unity)
add_test(NAME test_berry_http_logic COMMAND test_berry_http_logic)

# --- Test: berry_vm_basic (smoke test for host Berry VM harness) ---
add_executable(test_berry_vm_basic
    test_berry_vm_basic.cpp
    berry_test_modtab.c
)
target_link_libraries(test_berry_vm_basic PRIVATE unity berry_vm)
if(NOT MSVC)
    target_link_options(test_berry_vm_basic PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME test_berry_vm_basic COMMAND test_berry_vm_basic)

# --- Test: berry_fs (L1 host regression for Berry fs native bindings, real VM) ---
add_executable(test_berry_fs
    test_berry_fs.cpp
    berry_test_fs_modtab.c
    ${COMPONENT_DIR}/components/berry_lang/src/berry_fs.cpp
)
target_include_directories(test_berry_fs PRIVATE
    mocks
    ${COMPONENT_DIR}/components/berry_lang/src
    ${COMPONENT_DIR}/components/berry_lang/include
    ${COMPONENT_DIR}/components/filesystem/include
    ${COMPONENT_DIR}/components/shell/include
)
target_link_libraries(test_berry_fs PRIVATE unity berry_vm mock_esp vfs_path)
if(NOT MSVC)
    target_link_options(test_berry_fs PRIVATE -Wl,--gc-sections)
endif()
add_test(NAME test_berry_fs COMMAND test_berry_fs)
