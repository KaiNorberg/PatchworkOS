# The bootloader is weird and different.

set(BOOT_C_FLAGS
    -DNDEBUG
    -DGNU_EFI_USE_MS_ABI
    -D_BOOT_
    -fpic
    -ffreestanding
    -fno-builtin
    -fno-builtin-memcpy
    -fno-builtin-memset
    -fno-stack-protector
    -fno-stack-check
    -fshort-wchar
    ${PATCHWORK_ASM_ARCH_FLAGS}
)

patchwork_add_object_library(pw_boot_objects
    NO_COMMON_FLAGS
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/boot.c"
    C_FLAGS ${BOOT_C_FLAGS} -Wno-unused-command-line-argument
    EXTRA_DEPS patchwork_gnu_efi
)

set(GNUEFI_ARCH_DIR "${PATCHWORK_GNUEFI_WORK_DIR}/${PATCHWORK_EFI_ARCH}")
set(BOOT_SO "${CMAKE_BINARY_DIR}/boot/boot.so")

add_custom_command(
    OUTPUT "${BOOT_SO}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/boot"
    COMMAND "${PATCHWORK_LLD}"
        -shared -nostdlib -Bsymbolic -z norelro
        "-L${GNUEFI_ARCH_DIR}/lib"
        "-L${GNUEFI_ARCH_DIR}/gnuefi"
        "-T${PATCHWORK_GNUEFI_SOURCE_DIR}/gnuefi/elf_x86_64_efi.lds"
        "${GNUEFI_ARCH_DIR}/gnuefi/crt0-efi-${PATCHWORK_EFI_ARCH}.o"
        "$<TARGET_OBJECTS:pw_boot_objects>"
        -o "${BOOT_SO}"
        -lgnuefi -lefi
    DEPENDS
        pw_boot_objects
        "$<TARGET_OBJECTS:pw_boot_objects>"
        "${PATCHWORK_GNUEFI_STAMP}"
        "${PATCHWORK_GNUEFI_SOURCE_DIR}/gnuefi/elf_${PATCHWORK_EFI_ARCH}_efi.lds"
    COMMAND_EXPAND_LISTS
    VERBATIM
    COMMENT "Linking UEFI bootloader"
)

add_custom_command(
    OUTPUT "${PATCHWORK_BOOT_BIN}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${PATCHWORK_OUTPUT_DIR}/boot"
    COMMAND "${PATCHWORK_EFI_OBJCOPY}"
        -j .text -j .sdata -j .data -j .rodata
        -j .dynamic -j .dynsym
        -j .rel -j .rela -j .rel.* -j .rela.* -j .reloc
        --output-target efi-app-x86_64
        --subsystem=10
        "${BOOT_SO}" "${PATCHWORK_BOOT_BIN}"
    DEPENDS "${BOOT_SO}"
    COMMAND_EXPAND_LISTS
    VERBATIM
    COMMENT "Creating EFI bootloader"
)

add_custom_target(patchwork_boot_artifact DEPENDS "${PATCHWORK_BOOT_BIN}")
