patchwork_component(
    NAME kernel-headers
    VERSION 1.0.0
    TYPE data
    STAGE_FILES
        "${PATCHWORK_GENERATED_INCLUDE_DIR}/kernel/version.h::kernel/version.h"
)
add_dependencies(component_kernel-headers patchwork_generated_headers)
