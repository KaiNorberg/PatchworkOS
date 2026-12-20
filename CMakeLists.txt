cmake_minimum_required(VERSION 3.25)

if(NOT CMAKE_TOOLCHAIN_FILE)
    message(FATAL_ERROR
        "A cross toolchain is required. Configure with "
        "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_CURRENT_SOURCE_DIR}/tools/patchworkos-toolchain.cmake"
    )
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type (Debug or Release)" FORCE)
endif()

project(PatchworkOS LANGUAGES C ASM)

set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG" CACHE STRING "C flags for Release" FORCE)
set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O2 -g -DNDEBUG" CACHE STRING "C flags for RelWithDebInfo" FORCE)
set(CMAKE_C_FLAGS_MINSIZEREL "-O2 -DNDEBUG" CACHE STRING "C flags for MinSizeRel" FORCE)
set(CMAKE_C_FLAGS_DEBUG "-O0 -g3 -ggdb -fno-omit-frame-pointer -fno-inline" CACHE STRING "C flags for Debug" FORCE)
set(CMAKE_ASM_FLAGS_RELEASE "" CACHE STRING "ASM flags for Release" FORCE)
set(CMAKE_ASM_FLAGS_RELWITHDEBINFO "" CACHE STRING "ASM flags for RelWithDebInfo" FORCE)
set(CMAKE_ASM_FLAGS_MINSIZEREL "" CACHE STRING "ASM flags for MinSizeRel" FORCE)
set(CMAKE_ASM_FLAGS_DEBUG "" CACHE STRING "ASM flags for Debug" FORCE)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(PatchworkComponent)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(PATCHWORK_LLD NAMES ld.lld REQUIRED)
find_program(PATCHWORK_AR NAMES llvm-ar REQUIRED)
find_program(PATCHWORK_RANLIB NAMES llvm-ranlib REQUIRED)
find_program(PATCHWORK_EFI_OBJCOPY NAMES objcopy REQUIRED)
find_program(PATCHWORK_LLVM_OBJCOPY NAMES llvm-objcopy REQUIRED)
find_program(PATCHWORK_MAKE NAMES make REQUIRED)
find_program(PATCHWORK_TAR NAMES tar REQUIRED)
find_program(PATCHWORK_MFORMAT NAMES mformat REQUIRED)
find_program(PATCHWORK_MMD NAMES mmd REQUIRED)
find_program(PATCHWORK_MCOPY NAMES mcopy REQUIRED)
find_program(PATCHWORK_DD NAMES dd REQUIRED)
find_program(PATCHWORK_QEMU NAMES qemu-system-x86_64 REQUIRED)

set(PATCHWORK_CLANG "${CMAKE_C_COMPILER}")
set(PATCHWORK_CLANG_CONFIG "${CMAKE_SOURCE_DIR}/tools/patchworkos.cfg")
get_filename_component(PATCHWORK_TOOLCHAIN_FILE "${CMAKE_TOOLCHAIN_FILE}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
set(PATCHWORK_BUILD_TYPE "${CMAKE_BUILD_TYPE}")

set(PATCHWORK_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/bin" CACHE PATH "Directory for built OS images")
set(PATCHWORK_SYSROOT "${CMAKE_BINARY_DIR}/sysroot" CACHE PATH "Cross-compilation sysroot for ports")
option(PATCHWORK_TESTING "Build testing code paths and ACPICA runtime tests" OFF)
option(PATCHWORK_QEMU_EXIT_ON_PANIC "Make kernel panics exit QEMU" OFF)
option(PATCHWORK_QEMU_NOGRAPHIC "Run QEMU without a graphical display" OFF)
option(PATCHWORK_QEMU_GDB "Run QEMU with a GDB stub" OFF)

include(ProcessorCount)
ProcessorCount(_patchwork_nproc)
if(_patchwork_nproc EQUAL 0)
    set(_patchwork_nproc 8)
endif()

set(PATCHWORK_QEMU_MEMORY "2G" CACHE STRING "QEMU guest memory")
set(PATCHWORK_QEMU_CPUS "${_patchwork_nproc}" CACHE STRING "QEMU guest CPU count")
set(PATCHWORK_QEMU_MACHINE "q35" CACHE STRING "QEMU machine type")
set(PATCHWORK_QEMU_ARGS "" CACHE STRING "Extra arguments passed to QEMU")

set(PATCHWORK_BUILD_ROOT "${CMAKE_BINARY_DIR}")
set(PATCHWORK_BINARY_ROOT "${CMAKE_BINARY_DIR}")
set(PATCHWORK_STAGE_ROOT "${CMAKE_BINARY_DIR}/stage")
set(PATCHWORK_STAMPS_DIR "${CMAKE_BINARY_DIR}/stamps")
set(PATCHWORK_CONFIG_DIR "${CMAKE_BINARY_DIR}/config")
set(PATCHWORK_INITRD_ROOT "${CMAKE_BINARY_DIR}/initrd")
set(PATCHWORK_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(PATCHWORK_GENERATED_INCLUDE_DIR "${PATCHWORK_GENERATED_DIR}/include")
set(PATCHWORK_SYSROOT_STAMP "${PATCHWORK_SYSROOT}/.stamp")
set(PATCHWORK_COMPONENTS_FILE "${CMAKE_BINARY_DIR}/components.txt")

set(PATCHWORK_VENDOR_DIR "${CMAKE_SOURCE_DIR}/vendor")
set(PATCHWORK_GNUEFI_SOURCE_DIR "${PATCHWORK_VENDOR_DIR}/gnu-efi")
set(PATCHWORK_ACPICA_SOURCE_DIR "${PATCHWORK_VENDOR_DIR}/acpica")
set(PATCHWORK_REDUCT_SOURCE_DIR "${PATCHWORK_VENDOR_DIR}/reduct" CACHE PATH "Reduct source checkout")

set(PATCHWORK_KERNEL_BIN "${PATCHWORK_OUTPUT_DIR}/kernel/kernel")
set(PATCHWORK_BOOT_BIN "${PATCHWORK_OUTPUT_DIR}/boot/bootx64.efi")
set(PATCHWORK_INIT_BIN "${PATCHWORK_OUTPUT_DIR}/init/init")
set(PATCHWORK_INITRD_TAR "${PATCHWORK_OUTPUT_DIR}/initrd.tar")
set(PATCHWORK_IMAGE "${PATCHWORK_OUTPUT_DIR}/PatchworkOS.img")
set(PATCHWORK_OVMF_DIR "${PATCHWORK_VENDOR_DIR}/OVMFbin")
set(PATCHWORK_OVMF_CODE "${PATCHWORK_OVMF_DIR}/OVMF_CODE-pure-efi.fd")
set(PATCHWORK_OVMF_VARS_TEMPLATE "${PATCHWORK_OVMF_DIR}/OVMF_VARS-pure-efi.fd")
set(PATCHWORK_OVMF_VARS "${CMAKE_BINARY_DIR}/run/OVMF_VARS.fd")

if(NOT IS_DIRECTORY "${PATCHWORK_GNUEFI_SOURCE_DIR}")
    message(FATAL_ERROR
        "gnu-efi is missing. Run: ${Python3_EXECUTABLE} tools/fetch_dependencies.py"
    )
endif()
if(PATCHWORK_TESTING AND NOT IS_DIRECTORY "${PATCHWORK_ACPICA_SOURCE_DIR}")
    message(FATAL_ERROR
        "ACPICA test sources are missing. Run: ${Python3_EXECUTABLE} tools/fetch_dependencies.py"
    )
endif()

file(MAKE_DIRECTORY
    "${PATCHWORK_OUTPUT_DIR}"
    "${PATCHWORK_GENERATED_INCLUDE_DIR}/kernel"
    "${PATCHWORK_STAMPS_DIR}"
    "${PATCHWORK_CONFIG_DIR}"
    "${PATCHWORK_STAGE_ROOT}"
)

file(REMOVE "${PATCHWORK_GENERATED_INCLUDE_DIR}/boot")
file(REMOVE "${PATCHWORK_GENERATED_INCLUDE_DIR}/gnu-efi")
file(CREATE_LINK "${CMAKE_SOURCE_DIR}/boot/include" "${PATCHWORK_GENERATED_INCLUDE_DIR}/boot" SYMBOLIC)
file(CREATE_LINK "${PATCHWORK_GNUEFI_SOURCE_DIR}/inc" "${PATCHWORK_GENERATED_INCLUDE_DIR}/gnu-efi" SYMBOLIC)

set(PATCHWORK_CFLAGS_DISABLE_SIMD ${PATCHWORK_DISABLE_SIMD_FLAGS})

set(PATCHWORK_C_COMMON_FLAGS
    -std=gnu11
    -ffreestanding
    ${PATCHWORK_C_ARCH_FLAGS}
    -Wall
    -Wextra
    -Werror
    -Wno-pragmas
    -Wno-unused-function
    -Wno-unused-variable
    -Wno-ignored-qualifiers
    -Wno-unused-but-set-variable
    -Wno-implicit-fallthrough
    -Wno-unused-but-set-parameter
    -Wno-unused-parameter
    -Wno-missing-braces
    -Wno-override-init
    -Wno-unused-command-line-argument
)
set(PATCHWORK_ASM_COMMON_FLAGS
    -ffreestanding
    ${PATCHWORK_ASM_ARCH_FLAGS}
    -Wno-unused-command-line-argument
)
if(PATCHWORK_TESTING)
    list(APPEND PATCHWORK_C_COMMON_FLAGS -D_TESTING_)
    list(APPEND PATCHWORK_ASM_COMMON_FLAGS -D_TESTING_)
endif()

set(PATCHWORK_NATIVE_INCLUDE_DIRS
    "${PATCHWORK_GENERATED_INCLUDE_DIR}"
    "${CMAKE_SOURCE_DIR}/comp/core/kernel-headers/include"
    "${CMAKE_SOURCE_DIR}/comp/core/libc/include"
    "${CMAKE_SOURCE_DIR}/comp/core/libm/include"
    "${CMAKE_SOURCE_DIR}/comp/drivers/acpi/include"
    "${CMAKE_SOURCE_DIR}/comp/drivers/apic/include"
    "${CMAKE_SOURCE_DIR}/comp/libraries/libtar/include"
)
set(PATCHWORK_LIBC_SRC_DIR "${CMAKE_SOURCE_DIR}/comp/core/libc/src")

add_custom_target(patchwork_version_header
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/generate_version.py"
        --source-dir "${CMAKE_SOURCE_DIR}"
        --output "${PATCHWORK_GENERATED_INCLUDE_DIR}/kernel/version.h"
    BYPRODUCTS "${PATCHWORK_GENERATED_INCLUDE_DIR}/kernel/version.h"
    VERBATIM
    COMMENT "Checking generated version header"
)

add_custom_target(patchwork_generated_headers)
add_dependencies(patchwork_generated_headers patchwork_version_header)

if(PATCHWORK_TESTING)
    find_program(PATCHWORK_IASL NAMES iasl)
    if(NOT PATCHWORK_IASL)
        message(FATAL_ERROR
            "PATCHWORK_TESTING requires iasl. Install acpica-tools or configure with "
            "-DPATCHWORK_IASL=/path/to/iasl."
        )
    endif()
    set(PATCHWORK_ACPICA_TEST_HEADER "${PATCHWORK_GENERATED_INCLUDE_DIR}/acpica_tests/all_tests.h")
    add_custom_command(
        OUTPUT "${PATCHWORK_ACPICA_TEST_HEADER}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build_acpica_tests.py"
            --acpica-dir "${PATCHWORK_ACPICA_SOURCE_DIR}"
            --work-dir "${CMAKE_BINARY_DIR}/acpica-tests"
            --output-dir "${PATCHWORK_GENERATED_INCLUDE_DIR}/acpica_tests"
            --iasl "${PATCHWORK_IASL}"
        DEPENDS
            "${CMAKE_SOURCE_DIR}/tools/build_acpica_tests.py"
            "${CMAKE_SOURCE_DIR}/tools/dependencies.json"
            "${PATCHWORK_ACPICA_SOURCE_DIR}/.git/HEAD"
        VERBATIM
        COMMENT "Generating ACPICA runtime test data"
    )
    add_custom_target(patchwork_acpica_tests DEPENDS "${PATCHWORK_ACPICA_TEST_HEADER}")
    add_dependencies(patchwork_generated_headers patchwork_acpica_tests)
endif()

# gnu-efi is built out of tree using the same Clang target configuration.
set(PATCHWORK_GNUEFI_WORK_DIR "${CMAKE_BINARY_DIR}/gnu-efi")
set(PATCHWORK_GNUEFI_STAMP "${PATCHWORK_STAMPS_DIR}/gnu-efi.stamp")
file(GLOB_RECURSE PATCHWORK_GNUEFI_SOURCES CONFIGURE_DEPENDS
    "${PATCHWORK_GNUEFI_SOURCE_DIR}/*"
)
list(FILTER PATCHWORK_GNUEFI_SOURCES EXCLUDE REGEX "/\\.git(/|$)")
add_custom_command(
    OUTPUT "${PATCHWORK_GNUEFI_STAMP}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${PATCHWORK_GNUEFI_WORK_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
        "${PATCHWORK_GNUEFI_SOURCE_DIR}" "${PATCHWORK_GNUEFI_WORK_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${PATCHWORK_GNUEFI_WORK_DIR}/.git"
    COMMAND "${PATCHWORK_MAKE}"
        -C "${PATCHWORK_GNUEFI_WORK_DIR}"
        "ARCH=${PATCHWORK_EFI_ARCH}"
        "CC=${PATCHWORK_CLANG} --config ${PATCHWORK_CLANG_CONFIG} -isystem ${CMAKE_SOURCE_DIR}/comp/core/libc/include"
        "AR=${PATCHWORK_AR}"
        "LD=${PATCHWORK_LLD}"
        "OBJCOPY=${PATCHWORK_LLVM_OBJCOPY}"
        lib gnuefi
    COMMAND "${CMAKE_COMMAND}" -E touch "${PATCHWORK_GNUEFI_STAMP}"
    DEPENDS
        "${PATCHWORK_CLANG_CONFIG}"
        "${PATCHWORK_TOOLCHAIN_FILE}"
        ${PATCHWORK_GNUEFI_SOURCES}
    VERBATIM
    COMMENT "Building gnu-efi"
)
add_custom_target(patchwork_gnu_efi DEPENDS "${PATCHWORK_GNUEFI_STAMP}")

add_subdirectory(comp)
add_subdirectory(kernel)
add_subdirectory(boot)
add_subdirectory(init)

get_property(PATCHWORK_COMPONENT_METADATA GLOBAL PROPERTY PATCHWORK_COMPONENT_METADATA)
string(REPLACE ";" "\n" PATCHWORK_COMPONENT_METADATA_TEXT "${PATCHWORK_COMPONENT_METADATA}")
file(GENERATE OUTPUT "${PATCHWORK_COMPONENTS_FILE}" CONTENT "${PATCHWORK_COMPONENT_METADATA_TEXT}\n")
get_property(PATCHWORK_COMPONENT_STAMP_LIST GLOBAL PROPERTY PATCHWORK_COMPONENT_STAGE_STAMPS)

add_custom_command(
    OUTPUT "${PATCHWORK_INITRD_TAR}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build_initrd.py"
        --stage-root "${PATCHWORK_STAGE_ROOT}"
        --output-dir "${PATCHWORK_INITRD_ROOT}"
        --components-file "${PATCHWORK_COMPONENTS_FILE}"
        --tar "${PATCHWORK_INITRD_TAR}"
        --tar-program "${PATCHWORK_TAR}"
    DEPENDS
        ${PATCHWORK_COMPONENT_STAMP_LIST}
        "${PATCHWORK_COMPONENTS_FILE}"
        "${CMAKE_SOURCE_DIR}/tools/build_initrd.py"
    VERBATIM
    COMMENT "Packing initrd.tar"
)
add_custom_target(initrd DEPENDS "${PATCHWORK_INITRD_TAR}")

set(PATCHWORK_IMAGE_TMP "${PATCHWORK_IMAGE}.tmp")
add_custom_command(
    OUTPUT "${PATCHWORK_IMAGE}"
    COMMAND "${CMAKE_COMMAND}" -E rm -f "${PATCHWORK_IMAGE_TMP}"
    COMMAND "${PATCHWORK_DD}"
        if=/dev/zero "of=${PATCHWORK_IMAGE_TMP}" bs=2M count=64
    COMMAND "${PATCHWORK_MFORMAT}"
        -F -C -t 256 -h 16 -s 63 -v PATCHWORK
        -i "${PATCHWORK_IMAGE_TMP}" ::
    COMMAND "${PATCHWORK_MMD}" -i "${PATCHWORK_IMAGE_TMP}"
        ::/efi ::/efi/boot ::/boot
    COMMAND "${PATCHWORK_MCOPY}" -i "${PATCHWORK_IMAGE_TMP}"
        -s "${PATCHWORK_VENDOR_DIR}/startup.nsh" ::/
    COMMAND "${PATCHWORK_MCOPY}" -i "${PATCHWORK_IMAGE_TMP}"
        -s "${PATCHWORK_BOOT_BIN}" ::/efi/boot/
    COMMAND "${PATCHWORK_MCOPY}" -i "${PATCHWORK_IMAGE_TMP}"
        -s "${PATCHWORK_KERNEL_BIN}" ::/boot/
    COMMAND "${PATCHWORK_MCOPY}" -i "${PATCHWORK_IMAGE_TMP}"
        -s "${PATCHWORK_INIT_BIN}" ::/boot/
    COMMAND "${PATCHWORK_MCOPY}" -i "${PATCHWORK_IMAGE_TMP}"
        -s "${PATCHWORK_INITRD_TAR}" ::/boot/
    COMMAND "${CMAKE_COMMAND}" -E rename
        "${PATCHWORK_IMAGE_TMP}" "${PATCHWORK_IMAGE}"
    DEPENDS
        "${PATCHWORK_INITRD_TAR}"
        "${PATCHWORK_BOOT_BIN}"
        "${PATCHWORK_KERNEL_BIN}"
        "${PATCHWORK_INIT_BIN}"
        "${PATCHWORK_VENDOR_DIR}/startup.nsh"
    VERBATIM
    COMMENT "Building PatchworkOS.img"
)
add_custom_target(image ALL DEPENDS "${PATCHWORK_IMAGE}")

add_custom_target(kernel DEPENDS "${PATCHWORK_KERNEL_BIN}")
add_custom_target(boot DEPENDS "${PATCHWORK_BOOT_BIN}")
add_custom_target(init DEPENDS "${PATCHWORK_INIT_BIN}")

add_custom_target(format
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/format_code.py"
    USES_TERMINAL
    VERBATIM
)

add_custom_target(doxygen
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/generate_docs.py"
    USES_TERMINAL
    VERBATIM
)

add_custom_target(grub_loopback
    COMMAND "${CMAKE_COMMAND}" -E copy "${PATCHWORK_IMAGE}" /data/PatchworkOS.img
    DEPENDS "${PATCHWORK_IMAGE}"
    VERBATIM
)

add_custom_command(
    OUTPUT "${PATCHWORK_OVMF_VARS}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/run"
    COMMAND "${CMAKE_COMMAND}" -E copy
        "${PATCHWORK_OVMF_VARS_TEMPLATE}" "${PATCHWORK_OVMF_VARS}"
    DEPENDS "${PATCHWORK_OVMF_VARS_TEMPLATE}"
    VERBATIM
)

set(PATCHWORK_RUN_ARGS
    -M "${PATCHWORK_QEMU_MACHINE}"
    -drive "format=raw,file=${PATCHWORK_IMAGE}"
    -m "${PATCHWORK_QEMU_MEMORY}"
    -smp "${PATCHWORK_QEMU_CPUS}"
    -cpu qemu64
    -drive "if=pflash,format=raw,unit=0,file=${PATCHWORK_OVMF_CODE},readonly=on"
    -drive "if=pflash,format=raw,unit=1,file=${PATCHWORK_OVMF_VARS}"
)
if(PATCHWORK_QEMU_NOGRAPHIC)
    list(APPEND PATCHWORK_RUN_ARGS -nographic)
else()
    list(APPEND PATCHWORK_RUN_ARGS -display sdl -serial stdio)
endif()
if(NOT PATCHWORK_BUILD_TYPE STREQUAL "Debug")
    list(APPEND PATCHWORK_RUN_ARGS -no-shutdown -no-reboot)
endif()
if(PATCHWORK_QEMU_EXIT_ON_PANIC)
    list(APPEND PATCHWORK_RUN_ARGS -device isa-debug-exit)
endif()
if(PATCHWORK_QEMU_GDB)
    list(APPEND PATCHWORK_RUN_ARGS -s -S)
endif()
if(PATCHWORK_QEMU_ARGS)
    separate_arguments(_patchwork_extra_qemu_args NATIVE_COMMAND "${PATCHWORK_QEMU_ARGS}")
    list(APPEND PATCHWORK_RUN_ARGS ${_patchwork_extra_qemu_args})
endif()

add_custom_target(run
    COMMAND "${PATCHWORK_QEMU}" ${PATCHWORK_RUN_ARGS}
    DEPENDS "${PATCHWORK_IMAGE}" "${PATCHWORK_OVMF_VARS}"
    USES_TERMINAL
    VERBATIM
)
