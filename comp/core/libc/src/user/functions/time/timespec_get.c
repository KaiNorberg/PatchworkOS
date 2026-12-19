#include <libc/status.h>
#include <libc/syscall.h>
#include <time.h>

int timespec_get(struct timespec* ts, int base)
{
    if (ts == NULL || base != TIME_UTC)
    {
        return 0;
    }

    uint64_t seconds = 0;
    status_t status = syscall0(SYS_TIME, &seconds);
    if (IS_ERR(status))
    {
        return 0;
    }

    ts->tv_sec = (time_t)seconds;
    ts->tv_nsec = 0;
    return base;
}
