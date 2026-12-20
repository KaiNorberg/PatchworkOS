#pragma once

#include <dirent.h>
#include <libc/fs.h>
#include <stdbool.h>

#define _DIRENT_BUFFER_SIZE 4096

struct DIR
{
    fd_t fd;
    struct dirent entry;
    char buffer[_DIRENT_BUFFER_SIZE];
    size_t begin;
    size_t end;
    bool eof;
};
