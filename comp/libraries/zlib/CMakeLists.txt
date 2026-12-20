patchwork_add_port(
    NAME zlib
    VERSION 1.3.1
    SOURCE_DIR "${PATCHWORK_VENDOR_DIR}/zlib"
    BUILD_SYSTEM autoconf
    MAKE_TARGET libz.a
    DEPENDS libc
    CONFIGURE_ARGS
        --static
        --solo
)
