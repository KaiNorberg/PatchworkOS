#include <dirent.h>
#include <errno.h>
#include <libc/io.h>
#include <libc/status.h>
#include <stdlib.h>

#include "user/common/dirent.h"

int closedir(DIR* dir)
{
    if (dir == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    status_t status = iodrop(dir->fd);
    free(dir);

    if (IS_ERR(status))
    {
        errno = status_to_errno(status);
        return -1;
    }

    return 0;
}
