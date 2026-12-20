patchwork_component(
    NAME dynlink
    VERSION 1.0.0
    TYPE shared
    C_FLAGS -fvisibility=hidden
    LINK_FLAGS -Bsymbolic
)
