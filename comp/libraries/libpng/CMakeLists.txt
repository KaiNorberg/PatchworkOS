set(ZLIB_STAGE_DIR "${PATCHWORK_STAGE_ROOT}/comp/zlib/1.3.1")

patchwork_add_port(
    NAME libpng
    VERSION 1.0.0
    SOURCE_DIR "${PATCHWORK_VENDOR_DIR}/libpng"
    DEPENDS libc libm zlib
    CONFIGURE_ARGS
        -DPNG_SHARED=ON
        -DPNG_DEBUG_POSTFIX=
        -DPNG_STATIC=ON
        -DPNG_TESTS=OFF
        -DPNG_HAVE_LIBM_POW=1
        "-DZLIB_INCLUDE_DIR=${ZLIB_STAGE_DIR}/include"
        "-DZLIB_LIBRARY=${ZLIB_STAGE_DIR}/lib/libz.a"
        "-DZLIB_LIBRARY_RELEASE=${ZLIB_STAGE_DIR}/lib/libz.a"
    FLATTEN_INCLUDE libpng16
)
