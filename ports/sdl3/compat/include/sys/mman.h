






#ifndef LUMINA_COMPAT_SYS_MMAN_H
#define LUMINA_COMPAT_SYS_MMAN_H

#include <stddef.h>
#include <sys/types.h>

#define PROT_READ  0x1
#define PROT_WRITE 0x2

#define MAP_SHARED    0x01
#define MAP_PRIVATE   0x02
#define MAP_FIXED     0x10
#define MAP_ANONYMOUS 0x20

#define MAP_FAILED ((void *)-1)

#define MFD_CLOEXEC       0x0001U
#define MFD_ALLOW_SEALING 0x0002U

void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);
int munmap(void *addr, size_t length);
int memfd_create(const char *name, unsigned int flags);

#endif
