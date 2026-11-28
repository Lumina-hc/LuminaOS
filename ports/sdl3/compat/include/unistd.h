








#ifndef LUMINA_COMPAT_UNISTD_H
#define LUMINA_COMPAT_UNISTD_H

#include <stddef.h>
#include <sys/types.h>


#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2


#define _SC_PAGESIZE 30
#define _SC_PAGE_SIZE _SC_PAGESIZE

void _exit(int status) __attribute__((noreturn));
off_t lseek(int fd, off_t offset, int whence);



void *sbrk(long increment);



void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);
long sysconf(int name);
int getpid(void);
unsigned int sleep(unsigned int seconds);
int close(int fd);
long read(int fd, void *buf, size_t count);
long write(int fd, const void *buf, size_t count);
int ftruncate(int fd, off_t length);
int unlink(const char *path);
int pipe2(int fds[2], int flags);

#endif
