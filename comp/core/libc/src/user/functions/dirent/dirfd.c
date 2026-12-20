#include <dirent.h>
#include <errno.h>
#include <limits.h>

#include "user/common/dirent.h"

int dirfd(DIR* dir)
{
    if (dir == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    if (dir->fd > INT_MAX)
    {
        errno = EOVERFLOW;
        return -1;
    }

    return (int)dir->fd;
}
