#include <dirent.h>
#include <libc/io.h>

#include "user/common/dirent.h"

void rewinddir(DIR* dir)
{
    if (dir == NULL)
    {
        return;
    }

    ioseek(dir->fd, IOSEEK_START, 0, NULL);
    dir->begin = 0;
    dir->end = 0;
    dir->eof = false;
}
