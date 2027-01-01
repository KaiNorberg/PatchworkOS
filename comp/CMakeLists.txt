add_subdirectory(core/kernel-headers)
add_subdirectory(core/libc)
add_subdirectory(core/libm)

file(GLOB_RECURSE PATCHWORK_SYSROOT_HEADER_FILES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/comp/core/libc/include/*"
    "${CMAKE_SOURCE_DIR}/comp/core/libm/include/*"
)
add_custom_command(
    OUTPUT "${PATCHWORK_SYSROOT_STAMP}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf
        "${PATCHWORK_SYSROOT}/include" "${PATCHWORK_SYSROOT}/lib"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "${PATCHWORK_SYSROOT}/include" "${PATCHWORK_SYSROOT}/lib"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_SOURCE_DIR}/comp/core/libc/include" "${PATCHWORK_SYSROOT}/include"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${CMAKE_SOURCE_DIR}/comp/core/libm/include" "${PATCHWORK_SYSROOT}/include"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OUTPUT_DIR}/comp/libc.a" "${PATCHWORK_SYSROOT}/lib/libc.a"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OUTPUT_DIR}/comp/libc.so" "${PATCHWORK_SYSROOT}/lib/libc.so"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OUTPUT_DIR}/comp/libm.so" "${PATCHWORK_SYSROOT}/lib/libm.so"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OUTPUT_DIR}/comp/crt0.o" "${PATCHWORK_SYSROOT}/lib/crt0.o"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OUTPUT_DIR}/comp/crti.o" "${PATCHWORK_SYSROOT}/lib/crti.o"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OUTPUT_DIR}/comp/crtn.o" "${PATCHWORK_SYSROOT}/lib/crtn.o"
    COMMAND "${CMAKE_COMMAND}" -E touch "${PATCHWORK_SYSROOT_STAMP}"
    DEPENDS
        "${PATCHWORK_OUTPUT_DIR}/comp/libc.a"
        "${PATCHWORK_OUTPUT_DIR}/comp/libc.so"
        "${PATCHWORK_OUTPUT_DIR}/comp/libm.so"
        "${PATCHWORK_OUTPUT_DIR}/comp/crt0.o"
        "${PATCHWORK_OUTPUT_DIR}/comp/crti.o"
        "${PATCHWORK_OUTPUT_DIR}/comp/crtn.o"
        ${PATCHWORK_SYSROOT_HEADER_FILES}
    VERBATIM
    COMMENT "Building port sysroot"
)
add_custom_target(patchwork_sysroot DEPENDS "${PATCHWORK_SYSROOT_STAMP}")

add_subdirectory(core/dynlink)
add_subdirectory(core/modman)
add_subdirectory(core/authman)

add_subdirectory(drivers/acpi)
add_subdirectory(drivers/apic)
add_subdirectory(drivers/gop)
add_subdirectory(drivers/hpet)
add_subdirectory(drivers/ps2)
add_subdirectory(drivers/rtc)

add_subdirectory(fs/9p)

add_subdirectory(ipc/pipe)
add_subdirectory(ipc/shmem)

add_subdirectory(libraries/libtar)
add_subdirectory(libraries/zlib)
add_subdirectory(libraries/libpng)
add_subdirectory(libraries/freetype)

add_subdirectory(share/default_cursors)
add_subdirectory(share/default_icons)
add_subdirectory(share/default_wallpaper)

add_subdirectory(core/reduct)
