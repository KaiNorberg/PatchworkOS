set(ZLIB_STAGE_DIR "${PATCHWORK_STAGE_ROOT}/comp/zlib/1.3.1")
set(LIBPNG_STAGE_DIR "${PATCHWORK_STAGE_ROOT}/comp/libpng/1.0.0")

patchwork_add_port(
    NAME freetype
    VERSION 1.0.0
    SOURCE_DIR "${PATCHWORK_VENDOR_DIR}/freetype"
    DEPENDS libc libm libpng zlib
    CONFIGURE_ARGS
        -DBUILD_SHARED_LIBS=ON
        -DDISABLE_FORCE_DEBUG_POSTFIX=ON
        -DFT_DISABLE_BZIP2=ON
        -DFT_DISABLE_HARFBUZZ=ON
        -DFT_DISABLE_BROTLI=ON
        "-DZLIB_INCLUDE_DIR=${ZLIB_STAGE_DIR}/include"
        "-DZLIB_LIBRARY=${ZLIB_STAGE_DIR}/lib/libz.a"
        "-DZLIB_LIBRARY_RELEASE=${ZLIB_STAGE_DIR}/lib/libz.a"
        "-DPNG_PNG_INCLUDE_DIR=${LIBPNG_STAGE_DIR}/include"
        "-DPNG_LIBRARY=${LIBPNG_STAGE_DIR}/lib/libpng.so"
        "-DPNG_LIBRARY_RELEASE=${LIBPNG_STAGE_DIR}/lib/libpng.so"
    FLATTEN_INCLUDE freetype2
)
