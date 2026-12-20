#include <errno.h>
#include <libc/fs.h>
#include <libc/status.h>
#include <stdbool.h>
#include <stdlib.h>
#include <unistd.h>

char* getcwd(char* buffer, size_t size)
{
    bool allocated = false;

    if (buffer == NULL)
    {
        if (size != 0)
        {
            errno = EINVAL;
            return NULL;
        }

        buffer = malloc(MAX_PATH);
        if (buffer == NULL)
        {
            errno = ENOMEM;
            return NULL;
        }
        allocated = true;
        size = MAX_PATH;
    }
    else if (size == 0)
    {
        errno = EINVAL;
        return NULL;
    }

    status_t status = fdpath(FDROOT, FDCWD, buffer, size);
    if (IS_ERR(status))
    {
        int err = status_to_errno(status);
        if (err == ENAMETOOLONG)
        {
            err = ERANGE;
        }
        if (allocated)
        {
            free(buffer);
        }
        errno = err;
        return NULL;
    }

    return buffer;
}
