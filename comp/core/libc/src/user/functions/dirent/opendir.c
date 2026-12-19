#include <dirent.h>
#include <errno.h>
#include <libc/fs.h>
#include <libc/io.h>
#include <libc/status.h>
#include <stdlib.h>
#include <string.h>

#include "user/common/dirent.h"

DIR* opendir(const char* name)
{
    if (name == NULL || name[0] == '\0')
    {
        errno = EINVAL;
        return NULL;
    }

    fd_t fd;
    status_t status = iowalk(FDCWD, FDROOT, name, &fd);
    if (IS_ERR(status))
    {
        errno = status_to_errno(status);
        return NULL;
    }

    file_info_t info;
    status = ioquery(fd, &info);
    if (IS_ERR(status))
    {
        iodrop(fd);
        errno = status_to_errno(status);
        return NULL;
    }

    if ((info.mask & FILE_MASK_TYPE) == 0 || info.type != FILE_TYPE_DIRECTORY)
    {
        iodrop(fd);
        errno = ENOTDIR;
        return NULL;
    }

    DIR* dir = calloc(1, sizeof(DIR));
    if (dir == NULL)
    {
        iodrop(fd);
        errno = ENOMEM;
        return NULL;
    }

    dir->fd = fd;
    return dir;
}
