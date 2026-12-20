#include <dirent.h>
#include <errno.h>
#include <libc/io.h>
#include <libc/status.h>
#include <string.h>

#include "user/common/dirent.h"

struct dirent* readdir(DIR* dir)
{
    if (dir == NULL)
    {
        errno = EINVAL;
        return NULL;
    }

    while (true)
    {
        if (dir->begin < dir->end)
        {
            char* start = dir->buffer + dir->begin;
            size_t available = dir->end - dir->begin;
            char* terminator = memchr(start, '\0', available);

            if (terminator != NULL)
            {
                size_t length = (size_t)(terminator - start);
                dir->begin += length + 1;

                if (length == 0)
                {
                    continue;
                }

                if (length >= MAX_NAME)
                {
                    length = MAX_NAME - 1;
                }

                memcpy(dir->entry.d_name, start, length);
                dir->entry.d_name[length] = '\0';
                dir->entry.d_ino = 0;
                dir->entry.d_type = DT_UNKNOWN;
                return &dir->entry;
            }

            if (dir->begin > 0)
            {
                memmove(dir->buffer, start, available);
                dir->begin = 0;
                dir->end = available;
            }

            if (dir->end == sizeof(dir->buffer))
            {
                dir->begin = 0;
                dir->end = 0;
                errno = ENAMETOOLONG;
                return NULL;
            }
        }

        if (dir->eof)
        {
            return NULL;
        }

        size_t bytesRead = 0;
        status_t status =
            ioread(dir->fd, IOBUF(dir->buffer + dir->end, sizeof(dir->buffer) - dir->end), IOCUR, &bytesRead);
        if (IS_ERR(status))
        {
            errno = status_to_errno(status);
            return NULL;
        }

        if (IS_CODE(status, EOF))
        {
            dir->eof = true;
        }

        if (bytesRead == 0)
        {
            dir->eof = true;
            return NULL;
        }

        dir->end += bytesRead;
    }
}
