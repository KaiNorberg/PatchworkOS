file(GLOB_RECURSE LIBC_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/functions/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/functions/*.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/user/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/user/*.S"
)

set(LIBC_CRT_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/user/crt/crt0.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/user/crt/crti.S"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/user/crt/crtn.S"
)

patchwork_component(
    NAME libc
    VERSION 1.0.0
    TYPE static-shared
    SOURCES ${LIBC_SOURCES}
    CRT_SOURCES ${LIBC_CRT_SOURCES}
    INCLUDE_DIRS "${PATCHWORK_LIBC_SRC_DIR}"
    C_FLAGS -D__STDC_WANT_LIB_EXT1__=1
    ASM_FLAGS
        -D_PATCHWORK_OS_
        -D__STDC_WANT_LIB_EXT1__=1
    LINK_FLAGS -z noexecstack
)
