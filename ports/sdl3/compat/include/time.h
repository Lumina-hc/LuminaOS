




#ifndef LUMINA_COMPAT_TIME_H
#define LUMINA_COMPAT_TIME_H

#include <sys/types.h>

struct timespec {
    time_t tv_sec;
    long tv_nsec;
};

time_t time(time_t *tloc);

#define CLOCKS_PER_SEC 1000000L

#endif
