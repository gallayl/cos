if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(REQUIRES console filesystem input network system text_console ui esp_timer esp_hw_support
                          PRIV_REQUIRES esp_http_server light_sensor time_sync)
    return()
endif()

set(BERRY_REVISION "65fce31732a9bdb91cb42cfc86e2b40f16c57514")
set(COS_BERRY_SOURCE_DIR "${CMAKE_BINARY_DIR}/berry-source" CACHE PATH "Path to the pinned Berry source checkout")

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

execute_process(
    COMMAND git -C "${COS_BERRY_SOURCE_DIR}" rev-parse HEAD
    RESULT_VARIABLE BERRY_REVISION_RESULT
    OUTPUT_VARIABLE BERRY_CHECKED_OUT_REVISION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_VARIABLE BERRY_REVISION_ERROR
)
if(NOT BERRY_REVISION_RESULT EQUAL 0 OR NOT BERRY_CHECKED_OUT_REVISION STREQUAL BERRY_REVISION)
    message(FATAL_ERROR "Berry checkout does not match pinned revision ${BERRY_REVISION}: ${BERRY_REVISION_ERROR}")
endif()

find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(BERRY_GENERATE_DIR "${COS_BERRY_SOURCE_DIR}/generate")
set(BERRY_MARKER "${BERRY_GENERATE_DIR}/be_const_strtab.h")
file(MAKE_DIRECTORY "${BERRY_GENERATE_DIR}")

add_custom_command(
    OUTPUT "${BERRY_MARKER}"
    COMMAND "${Python3_EXECUTABLE}" "${COS_BERRY_SOURCE_DIR}/tools/coc/coc"
        -o "${BERRY_GENERATE_DIR}"
        "${COS_BERRY_SOURCE_DIR}/src"
        "${COS_BERRY_SOURCE_DIR}/default"
        -c "${CMAKE_CURRENT_SOURCE_DIR}/src/berry_conf.h"
    DEPENDS
        "${COS_BERRY_SOURCE_DIR}/tools/coc/coc"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/berry_conf.h"
    WORKING_DIRECTORY "${COS_BERRY_SOURCE_DIR}"
    COMMENT "Generating Berry constant tables"
    VERBATIM
)
add_custom_target(berry_generate DEPENDS "${BERRY_MARKER}")

file(GLOB BERRY_CORE_SOURCES "${COS_BERRY_SOURCE_DIR}/src/*.c")

idf_component_register(
    SRCS
        ${BERRY_CORE_SOURCES}
        "src/be_modtab.c"
        "src/be_port.c"
        "src/berry_ui.cpp"
        "src/berry_runtime.cpp"
        "src/berry_fs.cpp"
        "src/berry_network.cpp"
        "src/berry_system.cpp"
        "src/berry_light.cpp"
        "src/berry_http.cpp"
    INCLUDE_DIRS
        "include"
        "src"
        "${COS_BERRY_SOURCE_DIR}/src"
        "${COS_BERRY_SOURCE_DIR}/default"
        "${COS_BERRY_SOURCE_DIR}/generate"
    REQUIRES console filesystem input network system text_console ui esp_timer esp_hw_support time_sync
    PRIV_REQUIRES esp_http_server light_sensor
)

# Upstream be_filelib.c defines i_savecode unconditionally but only registers it
# when BE_USE_BYTECODE_SAVER is enabled. Suppress the resulting warning for this
# pinned upstream file when the saver is disabled in berry_conf.h.
set_source_files_properties("${COS_BERRY_SOURCE_DIR}/src/be_filelib.c"
    PROPERTIES COMPILE_OPTIONS "-Wno-unused-function"
)

add_dependencies(${COMPONENT_LIB} berry_generate)
