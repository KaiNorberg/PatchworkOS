file(GLOB INIT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.S"
)

patchwork_add_object_library(pw_init_objects
    SOURCES ${INIT_SOURCES}
    C_FLAGS -D__STDC_WANT_LIB_EXT1__=1
    ASM_FLAGS
        -D_PATCHWORK_OS_
        -D__STDC_WANT_LIB_EXT1__=1
    INCLUDE_DIRS "${PATCHWORK_LIBC_SRC_DIR}"
)

set(INIT_LINK_FLAGS
    -static
    -e _start_early
    -z noexecstack
)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    list(APPEND INIT_LINK_FLAGS -g)
endif()

add_custom_command(
    OUTPUT "${PATCHWORK_INIT_BIN}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${PATCHWORK_OUTPUT_DIR}/init"
    COMMAND "${PATCHWORK_LLD}"
        -o "${PATCHWORK_INIT_BIN}"
        "${PATCHWORK_OUTPUT_DIR}/comp/crt0.o"
        "${PATCHWORK_OUTPUT_DIR}/comp/crti.o"
        "$<TARGET_OBJECTS:pw_init_objects>"
        ${INIT_LINK_FLAGS}
        "${PATCHWORK_OUTPUT_DIR}/comp/libc.a"
        "${PATCHWORK_OUTPUT_DIR}/comp/crtn.o"
    DEPENDS
        pw_init_objects
        "$<TARGET_OBJECTS:pw_init_objects>"
        "${PATCHWORK_OUTPUT_DIR}/comp/libc.a"
        "${PATCHWORK_OUTPUT_DIR}/comp/crt0.o"
        "${PATCHWORK_OUTPUT_DIR}/comp/crti.o"
        "${PATCHWORK_OUTPUT_DIR}/comp/crtn.o"
    COMMAND_EXPAND_LISTS
    VERBATIM
    COMMENT "Linking init"
)

add_custom_target(patchwork_init_artifact DEPENDS "${PATCHWORK_INIT_BIN}")
