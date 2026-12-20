include_guard(GLOBAL)

# Add a C/ASM object library with the project-wide freestanding compiler flags.
function(patchwork_add_object_library target)
    cmake_parse_arguments(ARG "NO_COMMON_FLAGS" "" "SOURCES;C_FLAGS;ASM_FLAGS;INCLUDE_DIRS;DEPENDS;EXTRA_DEPS" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "patchwork_add_object_library(${target}) has no sources")
    endif()

    add_library(${target} OBJECT ${ARG_SOURCES})
    target_include_directories(${target} PRIVATE
        ${PATCHWORK_NATIVE_INCLUDE_DIRS}
        ${ARG_INCLUDE_DIRS}
    )

    set(_c_common_flags ${PATCHWORK_C_COMMON_FLAGS})
    set(_asm_common_flags ${PATCHWORK_ASM_COMMON_FLAGS})
    if(ARG_NO_COMMON_FLAGS)
        set(_c_common_flags "")
        set(_asm_common_flags "")
    endif()
    foreach(flag IN LISTS _c_common_flags ARG_C_FLAGS)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:C>:${flag}>")
    endforeach()
    foreach(flag IN LISTS _asm_common_flags ARG_ASM_FLAGS)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:ASM>:${flag}>")
    endforeach()

    if(TARGET patchwork_generated_headers)
        add_dependencies(${target} patchwork_generated_headers)
    endif()
    foreach(dep IN LISTS ARG_DEPENDS ARG_EXTRA_DEPS)
        add_dependencies(${target} ${dep})
    endforeach()
endfunction()

# Register a component's staged directory with the initrd and image targets.
function(patchwork_register_component name version stage_stamp devices)
    string(JOIN " " device_list ${devices})
    set_property(GLOBAL APPEND PROPERTY PATCHWORK_COMPONENT_METADATA "${name}|${version}|${device_list}")
    set_property(GLOBAL APPEND PROPERTY PATCHWORK_COMPONENT_STAGE_STAMPS "${stage_stamp}")
    set_property(GLOBAL PROPERTY PATCHWORK_COMPONENT_STAGE_${name} "${stage_stamp}")
endfunction()

# Add a native component. Component directories provide their own CMakeLists.txt
# calling this helper with NAME, VERSION, TYPE and optional build details.
function(patchwork_component)
    cmake_parse_arguments(ARG
        ""
        "NAME;VERSION;TYPE"
        "SOURCES;C_FLAGS;ASM_FLAGS;LINK_FLAGS;LINK_COMPONENTS;CRT_SOURCES;STAGE_FILES;DEVICES;INCLUDE_DIRS;EXTRA_DEPS"
        ${ARGN})

    if(NOT ARG_NAME OR NOT ARG_VERSION OR NOT ARG_TYPE)
        message(FATAL_ERROR "patchwork_component requires NAME, VERSION and TYPE")
    endif()
    set(_source_dir "${CMAKE_CURRENT_SOURCE_DIR}")
    set(_stage_dir "${PATCHWORK_STAGE_ROOT}/comp/${ARG_NAME}/${ARG_VERSION}")
    set(_stage_stamp "${PATCHWORK_STAMPS_DIR}/${ARG_NAME}.stage")

    string(TOUPPER "${ARG_TYPE}" _type_upper)
    set(_valid_types DATA EXECUTABLE SHARED STATIC STATIC-SHARED MODULE)
    if(NOT _type_upper IN_LIST _valid_types)
        message(FATAL_ERROR "unknown component type '${ARG_TYPE}' for ${ARG_NAME}")
    endif()

    set(_artifacts "")
    if(NOT _type_upper STREQUAL "DATA")
        set(_sources ${ARG_SOURCES})
        if(NOT _sources)
            file(GLOB_RECURSE _sources CONFIGURE_DEPENDS
                "${_source_dir}/src/*.c"
                "${_source_dir}/src/*.S"
            )
        endif()

        set(_c_flags ${ARG_C_FLAGS})
        set(_asm_flags ${ARG_ASM_FLAGS})
        if(_type_upper STREQUAL "MODULE")
            list(APPEND _c_flags
                ${PATCHWORK_CFLAGS_DISABLE_SIMD}
                ${PATCHWORK_MODULE_ARCH_FLAGS}
                -fno-strict-aliasing
                -fno-common
                -fPIC
                -D_KERNEL_MODULE_
                -D_KERNEL_
                -D__STDC_WANT_LIB_EXT1__=1
            )
            list(APPEND _asm_flags
                -fPIC
                -D_KERNEL_MODULE_
                -D_KERNEL_
                -D__STDC_WANT_LIB_EXT1__=1
            )
        elseif(_type_upper STREQUAL "SHARED" OR _type_upper STREQUAL "STATIC-SHARED")
            list(APPEND _c_flags -fPIC)
            list(APPEND _asm_flags -fPIC)
        endif()

        set(_crt_targets "")
        set(_crt_object_exprs "")
        set(_crt_copy_outputs "")
        set(_crt_copies_target "")
        if(ARG_CRT_SOURCES)
            set(_crt_index 0)
            foreach(_crt IN LISTS ARG_CRT_SOURCES)
                list(REMOVE_ITEM _sources "${_crt}")
                get_filename_component(_crt_name "${_crt}" NAME)
                string(REGEX REPLACE "\\.[^.]*$" "" _crt_base "${_crt_name}")
                set(_crt_target "pw_${ARG_NAME}_crt_${_crt_index}")
                patchwork_add_object_library(${_crt_target}
                    SOURCES "${_crt}"
                    C_FLAGS ${_c_flags}
                    ASM_FLAGS ${_asm_flags}
                    INCLUDE_DIRS ${ARG_INCLUDE_DIRS}
                )
                set(_crt_object_file "${PATCHWORK_OUTPUT_DIR}/comp/${_crt_base}.o")
                add_custom_command(
                    OUTPUT "${_crt_object_file}"
                    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_OBJECTS:${_crt_target}>" "${_crt_object_file}"
                    DEPENDS ${_crt_target} "$<TARGET_OBJECTS:${_crt_target}>"
                    COMMAND_EXPAND_LISTS
                    VERBATIM
                    COMMENT "Copying CRT object ${_crt_base}.o"
                )
                list(APPEND _crt_targets "${_crt_target}")
                list(APPEND _crt_object_exprs "$<TARGET_OBJECTS:${_crt_target}>")
                list(APPEND _crt_copy_outputs "${_crt_object_file}")
                math(EXPR _crt_index "${_crt_index} + 1")
            endforeach()
            unset(_crt_index)
            if(_crt_copy_outputs)
                set(_crt_copies_target pw_${ARG_NAME}_crt_copies)
                add_custom_target(${_crt_copies_target} DEPENDS ${_crt_copy_outputs})
            endif()
        endif()

        patchwork_add_object_library(pw_${ARG_NAME}_objects
            SOURCES ${_sources}
            C_FLAGS ${_c_flags}
            ASM_FLAGS ${_asm_flags}
            INCLUDE_DIRS
                "${_source_dir}/include"
                ${ARG_INCLUDE_DIRS}
            EXTRA_DEPS ${ARG_EXTRA_DEPS}
        )

        set(_link_inputs "")
        foreach(_dep IN LISTS ARG_LINK_COMPONENTS)
            get_property(_dep_artifact GLOBAL PROPERTY PATCHWORK_SHARED_ARTIFACT_${_dep})
            if(NOT _dep_artifact)
                message(FATAL_ERROR "component ${ARG_NAME} links ${_dep}, which has no shared artifact")
            endif()
            list(APPEND _link_inputs "${_dep_artifact}")
        endforeach()

        set(_all_objects "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>")
        foreach(_crt_target IN LISTS _crt_targets)
            list(APPEND _all_objects "$<TARGET_OBJECTS:${_crt_target}>")
        endforeach()
        set(_link_extra_flags "")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            list(APPEND _link_extra_flags -g)
        endif()

        if(_type_upper STREQUAL "EXECUTABLE")
            set(_artifact "${PATCHWORK_OUTPUT_DIR}/comp/${ARG_NAME}")
            add_custom_command(
                OUTPUT "${_artifact}"
                COMMAND "${PATCHWORK_CLANG}" --config "${PATCHWORK_CLANG_CONFIG}"
                    -nostdlib -Wl,-Bdynamic -o "${_artifact}"
                    "${PATCHWORK_OUTPUT_DIR}/comp/crt0.o"
                    "${PATCHWORK_OUTPUT_DIR}/comp/crti.o"
                    ${_all_objects}
                    ${_link_inputs}
                    -Wl,-dynamic-linker=/lib/dynlink.so
                    ${ARG_LINK_FLAGS}
                    ${_link_extra_flags}
                    "${PATCHWORK_OUTPUT_DIR}/comp/crtn.o"
                DEPENDS
                    pw_${ARG_NAME}_objects
                    "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>"
                    ${_crt_targets}
                    ${_crt_object_exprs}
                    "${PATCHWORK_OUTPUT_DIR}/comp/crt0.o"
                    "${PATCHWORK_OUTPUT_DIR}/comp/crti.o"
                    "${PATCHWORK_OUTPUT_DIR}/comp/crtn.o"
                    ${_link_inputs}
                    ${_crt_copy_outputs}
                    ${ARG_EXTRA_DEPS}
                COMMAND_EXPAND_LISTS
                VERBATIM
                COMMENT "Linking component ${ARG_NAME}"
            )
            list(APPEND _artifacts "${_artifact}")
        elseif(_type_upper STREQUAL "SHARED")
            set(_artifact "${PATCHWORK_OUTPUT_DIR}/comp/${ARG_NAME}.so")
            add_custom_command(
                OUTPUT "${_artifact}"
                COMMAND "${PATCHWORK_LLD}" -shared -soname "${ARG_NAME}.so" -o "${_artifact}"
                    ${_all_objects} ${ARG_LINK_FLAGS} ${_link_extra_flags}
                DEPENDS pw_${ARG_NAME}_objects "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>" ${_crt_targets} ${_crt_object_exprs} ${ARG_EXTRA_DEPS}
                COMMAND_EXPAND_LISTS
                VERBATIM
                COMMENT "Linking component ${ARG_NAME}"
            )
            list(APPEND _artifacts "${_artifact}")
            set_property(GLOBAL PROPERTY PATCHWORK_SHARED_ARTIFACT_${ARG_NAME} "${_artifact}")
        elseif(_type_upper STREQUAL "STATIC")
            set(_artifact "${PATCHWORK_OUTPUT_DIR}/comp/${ARG_NAME}.a")
            add_custom_command(
                OUTPUT "${_artifact}"
                COMMAND "${PATCHWORK_AR}" rcs "${_artifact}" ${_all_objects}
                DEPENDS pw_${ARG_NAME}_objects "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>" ${_crt_targets} ${_crt_object_exprs} ${ARG_EXTRA_DEPS}
                COMMAND_EXPAND_LISTS
                VERBATIM
                COMMENT "Archiving component ${ARG_NAME}"
            )
            list(APPEND _artifacts "${_artifact}")
        elseif(_type_upper STREQUAL "STATIC-SHARED")
            set(_static "${PATCHWORK_OUTPUT_DIR}/comp/${ARG_NAME}.a")
            set(_shared "${PATCHWORK_OUTPUT_DIR}/comp/${ARG_NAME}.so")
            add_custom_command(
                OUTPUT "${_static}"
                COMMAND "${PATCHWORK_AR}" rcs "${_static}" ${_all_objects}
                DEPENDS pw_${ARG_NAME}_objects "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>" ${_crt_targets} ${_crt_object_exprs} ${ARG_EXTRA_DEPS}
                COMMAND_EXPAND_LISTS
                VERBATIM
                COMMENT "Archiving component ${ARG_NAME}"
            )
            add_custom_command(
                OUTPUT "${_shared}"
                COMMAND "${PATCHWORK_LLD}" -shared -soname "${ARG_NAME}.so" -o "${_shared}"
                    ${_all_objects} ${ARG_LINK_FLAGS} ${_link_extra_flags}
                DEPENDS pw_${ARG_NAME}_objects "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>" ${_crt_targets} ${_crt_object_exprs} ${ARG_EXTRA_DEPS}
                COMMAND_EXPAND_LISTS
                VERBATIM
                COMMENT "Linking component ${ARG_NAME}"
            )
            list(APPEND _artifacts "${_static}" "${_shared}")
            set_property(GLOBAL PROPERTY PATCHWORK_SHARED_ARTIFACT_${ARG_NAME} "${_shared}")
        elseif(_type_upper STREQUAL "MODULE")
            set(_artifact "${PATCHWORK_OUTPUT_DIR}/comp/${ARG_NAME}.ko")
            set(_module_lds "${CMAKE_SOURCE_DIR}/comp/core/kernel-headers/include/kernel/module.lds")
            add_custom_command(
                OUTPUT "${_artifact}"
                COMMAND "${PATCHWORK_LLD}" -o "${_artifact}" ${_all_objects}
                    -shared
                    "-L${CMAKE_SOURCE_DIR}/comp/core/kernel-headers/include"
                    "-T${_module_lds}"
                    ${ARG_LINK_FLAGS}
                    ${_link_extra_flags}
                DEPENDS pw_${ARG_NAME}_objects "$<TARGET_OBJECTS:pw_${ARG_NAME}_objects>" ${_crt_targets} ${_crt_object_exprs} "${_module_lds}" ${ARG_EXTRA_DEPS}
                COMMAND_EXPAND_LISTS
                VERBATIM
                COMMENT "Linking module ${ARG_NAME}"
            )
            list(APPEND _artifacts "${_artifact}")
        endif()
    endif()

    set(_stage_args "")
    if(_type_upper STREQUAL "STATIC-SHARED")
        list(GET _artifacts 0 _static_artifact)
        list(GET _artifacts 1 _shared_artifact)
        list(APPEND _stage_args
            --artifact "${_static_artifact}" "lib/${ARG_NAME}.a"
            --artifact "${_shared_artifact}" "lib/${ARG_NAME}.so"
        )
    else()
        foreach(_artifact IN LISTS _artifacts)
            if(_type_upper STREQUAL "EXECUTABLE")
                list(APPEND _stage_args --artifact "${_artifact}" "bin/${ARG_NAME}")
            elseif(_type_upper STREQUAL "MODULE")
                list(APPEND _stage_args --artifact "${_artifact}" "mod/${ARG_NAME}.ko")
            elseif(_type_upper STREQUAL "STATIC")
                list(APPEND _stage_args --artifact "${_artifact}" "lib/${ARG_NAME}.a")
            elseif(_type_upper STREQUAL "SHARED")
                list(APPEND _stage_args --artifact "${_artifact}" "lib/${ARG_NAME}.so")
            else()
                message(FATAL_ERROR "cannot stage artifact type ${ARG_TYPE}")
            endif()
        endforeach()
    endif()

    set(_stage_inputs "")
    if(EXISTS "${_source_dir}/include")
        list(APPEND _stage_args --copy-dir "${_source_dir}/include" "include")
        file(GLOB_RECURSE _header_inputs CONFIGURE_DEPENDS "${_source_dir}/include/*")
        list(APPEND _stage_inputs ${_header_inputs})
    endif()
    if(EXISTS "${_source_dir}/share")
        list(APPEND _stage_args --copy-dir "${_source_dir}/share" "share")
        file(GLOB_RECURSE _share_inputs CONFIGURE_DEPENDS "${_source_dir}/share/*")
        list(APPEND _stage_inputs ${_share_inputs})
    endif()
    foreach(_entry IN LISTS ARG_STAGE_FILES)
        string(REPLACE "::" ";" _pair "${_entry}")
        list(LENGTH _pair _pair_len)
        if(NOT _pair_len EQUAL 2)
            message(FATAL_ERROR "STAGE_FILES entry must be SRC::DEST: ${_entry}")
        endif()
        list(GET _pair 0 _source)
        list(GET _pair 1 _dest)
        list(APPEND _stage_args --copy-file "${_source}" "${_dest}")
        list(APPEND _stage_inputs "${_source}")
    endforeach()

    list(APPEND _stage_inputs
        "${_source_dir}/manifest.scon"
        "${CMAKE_SOURCE_DIR}/tools/stage_component.py"
    )
    if(_artifacts)
        list(APPEND _stage_inputs ${_artifacts})
    endif()

    add_custom_command(
        OUTPUT "${_stage_stamp}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/stage_component.py"
            --stage-dir "${_stage_dir}"
            --stamp "${_stage_stamp}"
            --manifest "${_source_dir}/manifest.scon"
            ${_stage_args}
        DEPENDS ${_stage_inputs}
        COMMAND_EXPAND_LISTS
        VERBATIM
        COMMENT "Staging component ${ARG_NAME} ${ARG_VERSION}"
    )
    add_custom_target(component_${ARG_NAME} DEPENDS "${_stage_stamp}")
    if(_crt_copies_target)
        add_dependencies(component_${ARG_NAME} ${_crt_copies_target})
    endif()
    patchwork_register_component("${ARG_NAME}" "${ARG_VERSION}" "${_stage_stamp}" "${ARG_DEVICES}")
endfunction()

# Add a third-party port. Ports are built in a separate CMake invocation with
# the project toolchain and staged through a normalization step.
function(patchwork_add_port)
    cmake_parse_arguments(ARG
        ""
        "NAME;VERSION;SOURCE_DIR;BUILD_SYSTEM;MAKE_TARGET"
        "CONFIGURE_ARGS;DEPENDS;FLATTEN_INCLUDE"
        ${ARGN})
    if(NOT ARG_NAME OR NOT ARG_VERSION OR NOT ARG_SOURCE_DIR)
        message(FATAL_ERROR "patchwork_add_port requires NAME, VERSION and SOURCE_DIR")
    endif()
    if(NOT IS_DIRECTORY "${ARG_SOURCE_DIR}")
        message(FATAL_ERROR
            "port ${ARG_NAME} source directory does not exist: ${ARG_SOURCE_DIR}\n"
            "Run python3 tools/fetch_dependencies.py to populate vendor/."
        )
    endif()

    set(_source_dir "${CMAKE_CURRENT_SOURCE_DIR}")
    set(_stage_dir "${PATCHWORK_STAGE_ROOT}/comp/${ARG_NAME}/${ARG_VERSION}")
    set(_stage_stamp "${PATCHWORK_STAMPS_DIR}/${ARG_NAME}.stage")

    file(GLOB_RECURSE _port_sources CONFIGURE_DEPENDS LIST_DIRECTORIES false "${ARG_SOURCE_DIR}/*")
    list(FILTER _port_sources EXCLUDE REGEX "/(\\.git|build[^/]*|\\.cache|CMakeFiles)(/|$)")

    set(_dependency_stamps "")
    foreach(_dep IN LISTS ARG_DEPENDS)
        get_property(_dep_stamp GLOBAL PROPERTY PATCHWORK_COMPONENT_STAGE_${_dep})
        if(NOT _dep_stamp)
            message(FATAL_ERROR "port ${ARG_NAME} depends on unknown component ${_dep}")
        endif()
        list(APPEND _dependency_stamps "${_dep_stamp}")
    endforeach()

    if(NOT ARG_BUILD_SYSTEM)
        set(ARG_BUILD_SYSTEM cmake)
    endif()
    set(_build_script "${CMAKE_SOURCE_DIR}/tools/build_port.py")
    if(ARG_BUILD_SYSTEM STREQUAL "autoconf")
        set(_build_script "${CMAKE_SOURCE_DIR}/tools/build_autoconf_port.py")
    endif()

    set(_config_file "${PATCHWORK_CONFIG_DIR}/port_${ARG_NAME}.txt")
    string(REPLACE ";" "\n" _config_text "${ARG_CONFIGURE_ARGS}")
    set(_config_text
        "source=${ARG_SOURCE_DIR}\n"
        "sysroot=${PATCHWORK_SYSROOT}\n"
        "build_type=${PATCHWORK_BUILD_TYPE}\n"
        "toolchain=${PATCHWORK_TOOLCHAIN_FILE}\n"
        "clang_config=${PATCHWORK_CLANG_CONFIG}\n"
        "build_system=${ARG_BUILD_SYSTEM}\n"
        "make_target=${ARG_MAKE_TARGET}\n"
        "build_script=${_build_script}\n"
        "dependencies=${_dependency_stamps}\n"
        "${_config_text}\n"
    )
    file(GENERATE OUTPUT "${_config_file}" CONTENT "${_config_text}")

    if(ARG_BUILD_SYSTEM STREQUAL "cmake")
        set(_command
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/build_port.py"
            --name "${ARG_NAME}"
            --source "${ARG_SOURCE_DIR}"
            --build-dir "${PATCHWORK_BINARY_ROOT}/ports/${ARG_NAME}/build"
            --install-dir "${PATCHWORK_BINARY_ROOT}/ports/${ARG_NAME}/install"
            --stage-dir "${_stage_dir}"
            --manifest "${_source_dir}/manifest.scon"
            --stamp "${_stage_stamp}"
            --generator "${CMAKE_GENERATOR}"
            --cmake "${CMAKE_COMMAND}"
            --toolchain "${PATCHWORK_TOOLCHAIN_FILE}"
            --sysroot "${PATCHWORK_SYSROOT}"
            --build-type "${PATCHWORK_BUILD_TYPE}"
        )
    elseif(ARG_BUILD_SYSTEM STREQUAL "autoconf")
        set(_command
            "${Python3_EXECUTABLE}" "${_build_script}"
            --name "${ARG_NAME}"
            --source "${ARG_SOURCE_DIR}"
            --build-dir "${PATCHWORK_BINARY_ROOT}/ports/${ARG_NAME}/build"
            --install-dir "${PATCHWORK_BINARY_ROOT}/ports/${ARG_NAME}/install"
            --stage-dir "${_stage_dir}"
            --manifest "${_source_dir}/manifest.scon"
            --stamp "${_stage_stamp}"
            --clang "${PATCHWORK_CLANG}"
            --clang-config "${PATCHWORK_CLANG_CONFIG}"
            --sysroot "${PATCHWORK_SYSROOT}"
            --ar "${PATCHWORK_AR}"
            --ranlib "${PATCHWORK_RANLIB}"
            --make "${PATCHWORK_MAKE}"
            --build-type "${PATCHWORK_BUILD_TYPE}"
        )
        if(ARG_MAKE_TARGET)
            list(APPEND _command --make-target "${ARG_MAKE_TARGET}")
        endif()
    else()
        message(FATAL_ERROR "unknown build system '${ARG_BUILD_SYSTEM}' for port ${ARG_NAME}")
    endif()
    foreach(_arg IN LISTS ARG_CONFIGURE_ARGS)
        list(APPEND _command "--configure-arg=${_arg}")
    endforeach()
    foreach(_include_dir IN LISTS ARG_FLATTEN_INCLUDE)
        list(APPEND _command "--flatten-include=${_include_dir}")
    endforeach()

    add_custom_command(
        OUTPUT "${_stage_stamp}"
        COMMAND ${_command}
        DEPENDS
            ${_port_sources}
            ${_dependency_stamps}
            "${_config_file}"
            "${PATCHWORK_SYSROOT_STAMP}"
            "${_source_dir}/manifest.scon"
            "${_build_script}"
            "${PATCHWORK_TOOLCHAIN_FILE}"
            "${PATCHWORK_CLANG_CONFIG}"
        COMMAND_EXPAND_LISTS
        VERBATIM
        COMMENT "Building port ${ARG_NAME}"
    )
    add_custom_target(component_${ARG_NAME} DEPENDS "${_stage_stamp}")
    set_property(GLOBAL PROPERTY PATCHWORK_COMPONENT_STAGE_${ARG_NAME} "${_stage_stamp}")
    patchwork_register_component("${ARG_NAME}" "${ARG_VERSION}" "${_stage_stamp}" "")
endfunction()
