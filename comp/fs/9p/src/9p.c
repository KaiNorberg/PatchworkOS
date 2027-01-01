#include <kernel/module/module.h>

status_t _module_procedure(const module_event_t* event)
{
    switch (event->type)
    {
    case MODULE_EVENT_LOAD:
        return OK;
    case MODULE_EVENT_UNLOAD:
        break;
    default:
        break;
    }

    return OK;
}