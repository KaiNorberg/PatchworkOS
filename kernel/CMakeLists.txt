file(GLOB_RECURSE KERNEL_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.S"
)
file(GLOB_RECURSE KERNEL_LIBC_SOURCES CONFIGURE_DEPENDS
    "${PATCHWORK_LIBC_SRC_DIR}/common/*.c"
    "${PATCHWORK_LIBC_SRC_DIR}/common/*.S"
    "${PATCHWORK_LIBC_SRC_DIR}/functions/*.c"
    "${PATCHWORK_LIBC_SRC_DIR}/functions/*.S"
)

set(KERNEL_C_FLAGS
    ${PATCHWORK_CFLAGS_DISABLE_SIMD}
    ${PATCHWORK_KERNEL_ARCH_FLAGS}
    -D_KERNEL_
    -D__STDC_WANT_LIB_EXT1__=1
)
if(PATCHWORK_QEMU_EXIT_ON_PANIC)
    list(APPEND KERNEL_C_FLAGS -DQEMU_EXIT_ON_PANIC)
endif()
set(KERNEL_ASM_FLAGS
    -D_PATCHWORK_OS_
    -D_KERNEL_
    -D__STDC_WANT_LIB_EXT1__=1
)

patchwork_add_object_library(pw_kernel_objects
    SOURCES ${KERNEL_SOURCES}
    C_FLAGS ${KERNEL_C_FLAGS}
    ASM_FLAGS ${KERNEL_ASM_FLAGS}
    INCLUDE_DIRS "${PATCHWORK_LIBC_SRC_DIR}"
)
patchwork_add_object_library(pw_kernel_libc_objects
    SOURCES ${KERNEL_LIBC_SOURCES}
    C_FLAGS ${KERNEL_C_FLAGS}
    ASM_FLAGS ${KERNEL_ASM_FLAGS}
    INCLUDE_DIRS "${PATCHWORK_LIBC_SRC_DIR}"
)

set(KERNEL_LINK_FLAGS
    -z noexecstack
    -z max-page-size=0x1000
    -z norelro
    -T "${CMAKE_CURRENT_SOURCE_DIR}/linker.lds"
)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    list(APPEND KERNEL_LINK_FLAGS -g)
endif()

add_custom_command(
    OUTPUT "${PATCHWORK_KERNEL_BIN}"
    COMMAND "${PATCHWORK_LLD}" ${KERNEL_LINK_FLAGS}
        -o "${PATCHWORK_KERNEL_BIN}"
        "$<TARGET_OBJECTS:pw_kernel_objects>"
        "$<TARGET_OBJECTS:pw_kernel_libc_objects>"
    DEPENDS
        pw_kernel_objects
        pw_kernel_libc_objects
        "$<TARGET_OBJECTS:pw_kernel_objects>"
        "$<TARGET_OBJECTS:pw_kernel_libc_objects>"
        "${CMAKE_CURRENT_SOURCE_DIR}/linker.lds"
    COMMAND_EXPAND_LISTS
    VERBATIM
    COMMENT "Linking kernel"
)

add_custom_target(patchwork_kernel_artifact DEPENDS "${PATCHWORK_KERNEL_BIN}")
