#include <errno.h>
#include <libc/fs.h>
#include <libc/io.h>
#include <libc/status.h>
#include <unistd.h>

int chdir(const char* path)
{
    if (path == NULL)
    {
        errno = EINVAL;
        return -1;
    }

    fd_t dirFd;
    status_t status = iowalk(FDCWD, FDROOT, path, &dirFd);
    if (IS_ERR(status))
    {
        errno = status_to_errno(status);
        return -1;
    }

    file_info_t info;
    status = ioquery(dirFd, &info);
    if (IS_ERR(status))
    {
        iodrop(dirFd);
        errno = status_to_errno(status);
        return -1;
    }

    if ((info.mask & FILE_MASK_TYPE) == 0 || info.type != FILE_TYPE_DIRECTORY)
    {
        iodrop(dirFd);
        errno = ENOTDIR;
        return -1;
    }

    fd_t cwd = FDCWD;
    status = fddup(dirFd, &cwd);
    iodrop(dirFd);
    if (IS_ERR(status))
    {
        errno = status_to_errno(status);
        return -1;
    }

    return 0;
}
