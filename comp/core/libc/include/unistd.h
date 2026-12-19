#ifndef _UNISTD_H
#define _UNISTD_H 1

#ifdef __cplusplus
extern "C"
{
#endif

#include "_libc/size_t.h"

#define _SC_NPROCESSORS_ONLN 84

long int sysconf(int name);

char* getcwd(char* buffer, size_t size);

int chdir(const char* path);

#ifdef __cplusplus
}
#endif

#endif