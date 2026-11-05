#ifndef _UNISTD_H
#define _UNISTD_H 1

#ifdef __cplusplus
extern "C"
{
#endif

#define _SC_NPROCESSORS_ONLN 84

long int sysconf(int name);

#ifdef __cplusplus
}
#endif

#endif