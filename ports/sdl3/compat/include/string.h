








#ifndef LUMINA_COMPAT_STRING_H
#define LUMINA_COMPAT_STRING_H

#include <stddef.h>



extern int errno;
char *strerror(int errnum);
#define EPERM   1
#define ENOENT  2
#define EINTR   4
#define EIO     5
#define EBADF   9
#define EAGAIN  11
#define ENOMEM  12
#define EACCES  13
#define EEXIST  17
#define EINVAL  22
#define ENOSYS  38

#endif
