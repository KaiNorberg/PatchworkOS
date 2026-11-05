#include <unistd.h>
#include <errno.h>

long int sysconf(int name)
{
    /// @todo Finish implementing `sysconf()`.
    switch (name)
    {
    case _SC_NPROCESSORS_ONLN:
        return 8; /// @todo Replace `_SC_NPROCESSORS_ONLN` placeholder.
    default:
        errno = EINVAL;
        return -1;
    }
}