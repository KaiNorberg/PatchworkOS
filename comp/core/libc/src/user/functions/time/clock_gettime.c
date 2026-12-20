#include <errno.h>
#include <libc/status.h>
#include <libc/syscall.h>
#include <time.h>

int clock_gettime(clockid_t clockId, struct timespec* tp)
{
    if (tp == NULL)
    {
        errno = EFAULT;
        return -1;
    }

    uint64_t value = 0;
    status_t status;

    switch (clockId)
    {
        case CLOCK_MONOTONIC:
        {
            // PatchworkOS's SYS_CLOCK reports nanoseconds since process creation.
            status = syscall0(SYS_CLOCK, &value);
            if (IS_ERR(status))
            {
                errno = status_to_errno(status);
                return -1;
            }

            tp->tv_sec = (time_t)(value / CLOCKS_PER_SEC);
            tp->tv_nsec = (long)(value % CLOCKS_PER_SEC);
            return 0;
        }

        case CLOCK_REALTIME:
        {
            status = syscall0(SYS_TIME, &value);
            if (IS_ERR(status))
            {
                errno = status_to_errno(status);
                return -1;
            }

            tp->tv_sec = (time_t)value;
            tp->tv_nsec = 0;
            return 0;
        }

        default:
        {
            errno = EINVAL;
            return -1;
        }
    }
}
