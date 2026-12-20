#ifndef _DIRENT_H
#define _DIRENT_H 1

#if defined(__cplusplus)
extern "C"
{
#endif

#include <sys/types.h>

#include "_libc/MAX_NAME.h"

/**
 * @brief Directory entry type values.
 *
 * PatchworkOS directory streams do not carry entry types, so entries are reported as `DT_UNKNOWN` and callers must
 * query the entry with `stat()` if they need its type.
 *
 * @see https://pubs.opengroup.org/onlinepubs/9799919799/basedefs/dirent.h.html
 * 
 * @{
 */
#define DT_UNKNOWN 0
#define DT_FIFO 1
#define DT_CHR 2
#define DT_DIR 4
#define DT_BLK 6
#define DT_REG 8
#define DT_LNK 10
#define DT_SOCK 12
/// @}

typedef struct DIR DIR;

struct dirent
{
    ino_t d_ino;             ///< File serial number, always `0` as PatchworkOS directory streams only carry names.
    unsigned char d_type;    ///< Entry type, always `DT_UNKNOWN`.
    char d_name[MAX_NAME];   ///< Null-terminated name of the entry.
};

DIR* opendir(const char* name);

struct dirent* readdir(DIR* dir);

int closedir(DIR* dir);

void rewinddir(DIR* dir);

int dirfd(DIR* dir);

#ifdef __cplusplus
}
#endif

#endif
