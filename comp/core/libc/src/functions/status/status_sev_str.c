#include <libc/status.h>

const char* _severityStrings[] = {
    [STATUS_SEV_INFO] = "info",
    [STATUS_SEV_ERR] = "error",
};

const char* status_sev_str(status_sev_t sev)
{
    if (sev < STATUS_SEV_INFO || sev > STATUS_SEV_ERR)
    {
        return "unknown";
    }
    return _severityStrings[sev];
}