















#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <poll.h>
#include <signal.h>
#include <time.h>


#define SYS_EXIT     0
#define SYS_SLEEP    20
#define SYS_YIELD    39
#define SYS_DEBUG    47

static inline long lumina_syscall(long n, long a1, long a2, long a3, long a4)
{
    long r;
    __asm__ volatile (
        "int $0x80"
        : "=a"(r)
        : "a"(n), "D"(a1), "S"(a2), "d"(a3), "c"(a4)
        : "memory");
    return r;
}

extern int lumina_wl_close_fd(int fd);


int errno;

char *strerror(int errnum)
{
    switch (errnum) {
    case ENOENT:  return "No such file or directory";
    case EINTR:   return "Interrupted system call";
    case EIO:     return "Input/output error";
    case EBADF:   return "Bad file descriptor";
    case EAGAIN:  return "Resource temporarily unavailable";
    case ENOMEM:  return "Cannot allocate memory";
    case EACCES:  return "Permission denied";
    case EEXIST:  return "File exists";
    case EINVAL:  return "Invalid argument";
    case ENOSYS:  return "Function not implemented";
    default:      return "Unknown error";
    }
}















#ifndef LUMINA_SDL_HEAP_SIZE
#define LUMINA_SDL_HEAP_SIZE (1u * 1024u * 1024u)
#endif

static char lumina_sdl_heap[LUMINA_SDL_HEAP_SIZE]
    __attribute__((aligned(4096)));
static char *lumina_brk = lumina_sdl_heap;
static char *lumina_brk_start = lumina_sdl_heap;
static char *lumina_brk_end = lumina_sdl_heap + LUMINA_SDL_HEAP_SIZE;

void *sbrk(long increment)
{
    char *old = lumina_brk;

    if (increment == 0) {
        return old;
    }
    if (increment > 0) {

        unsigned long incr = ((unsigned long)increment + 4095ul) & ~4095ul;
        if ((unsigned long)(lumina_brk_end - lumina_brk) < incr) {
            return (void *)-1;
        }
        lumina_brk += incr;
        return old;
    } else {
        long shr = -increment;


        if ((long)(lumina_brk - lumina_brk_start) < shr) {
            return (void *)-1;
        }
        lumina_brk -= shr;
        return old;
    }
}


int sched_yield(void)
{
    lumina_syscall(SYS_YIELD, 0, 0, 0, 0);
    return 0;
}

long sysconf(int name)
{
    (void)name;
    return 4096;
}

void _exit(int status)
{
    lumina_syscall(SYS_EXIT, status, 0, 0, 0);
    for (;;) { }
}


void lumina_sys_exit(void)
{
    lumina_syscall(SYS_EXIT, 0, 0, 0, 0);
    for (;;) { }
}

void abort(void)
{
    _exit(134);
}

void exit(int status)
{
    _exit(status);
}

int getpid(void)
{


    return 0;
}

long read(int fd, void *buf, size_t count)
{
    (void)fd; (void)buf; (void)count;
    return -1;
}

long write(int fd, const void *buf, size_t count)
{
    char line[256];
    size_t n = 0;

    if (!buf) {
        return -1;
    }
    if (fd != 1 && fd != 2) {
        return (long)count;
    }
    for (size_t i = 0; i < count && n < sizeof(line) - 1; i++) {
        char ch = ((const char *)buf)[i];
        if (ch == '\n' || ch == '\r') {
            if (n) {
                line[n] = '\0';
                lumina_syscall(SYS_DEBUG, (long)line, 0, 0, 0);
                lumina_syscall(SYS_DEBUG, (long)"\n", 0, 0, 0);
                n = 0;
            }
            continue;
        }
        line[n++] = ch;
    }
    if (n) {
        line[n] = '\0';
        lumina_syscall(SYS_DEBUG, (long)line, 0, 0, 0);
        lumina_syscall(SYS_DEBUG, (long)"\n", 0, 0, 0);
    }
    return (long)count;
}

int close(int fd)
{
    if (lumina_wl_close_fd(fd) == 0) {
        return 0;
    }
    return -1;
}

off_t lseek(int fd, off_t offset, int whence)
{
    (void)fd; (void)offset; (void)whence;
    return (off_t)-1;
}



int stat(const char *path, struct stat *buf)
{
    (void)path; (void)buf;
    return -1;
}

time_t time(time_t *tloc)
{

    if (tloc) {
        *tloc = 0;
    }
    return 0;
}







int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;
    while (n--) {
        if (*x != *y) {
            return (int)*x - (int)*y;
        }
        x++;
        y++;
    }
    return 0;
}







extern int lumina_wl_memfd_create(const char *name, unsigned flags);
extern int lumina_wl_ftruncate(int fd, long size);
extern void *lumina_wl_map_fd(int fd);
extern int lumina_wl_poll_fd(int fd, int timeout_ms);
extern int lumina_wl_close_fd(int fd);

int memfd_create(const char *name, unsigned int flags)
{
    return lumina_wl_memfd_create(name, flags);
}

int ftruncate(int fd, off_t length)
{
    return lumina_wl_ftruncate(fd, (long)length);
}

void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset)
{
    void *map;

    (void)addr;
    (void)length;
    (void)prot;
    (void)flags;
    (void)offset;

    map = lumina_wl_map_fd(fd);
    return map ? map : MAP_FAILED;
}

int munmap(void *addr, size_t length)
{
    (void)addr;
    (void)length;
    return 0;
}

int fcntl(int fd, int cmd, ...)
{
    (void)fd;
    (void)cmd;
    return 0;
}

int unlink(const char *path)
{
    (void)path;
    return 0;
}

int pipe2(int fds[2], int flags)
{
    (void)flags;
    if (fds) {
        fds[0] = -1;
        fds[1] = -1;
    }
    return -1;
}

int mkostemp(char *template, int flags)
{
    (void)template;
    (void)flags;
    errno = ENOSYS;
    return -1;
}

int poll(struct pollfd *fds, nfds_t nfds, int timeout)
{
    int ready = 0;

    for (nfds_t i = 0; i < nfds; i++) {
        int r;
        fds[i].revents = 0;
        r = lumina_wl_poll_fd(fds[i].fd, ready ? 0 : timeout);
        if (r < 0) {

            r = 1;
        }
        if (r > 0) {
            fds[i].revents = fds[i].events;
            ready++;
        }
    }
    return ready;
}


int sigemptyset(sigset_t *set)
{
    if (set) {
        *set = 0;
    }
    return 0;
}

int sigaddset(sigset_t *set, int sig)
{
    if (set) {
        *set |= (sigset_t)1 << (sig & 63);
    }
    return 0;
}

int sigprocmask(int how, const sigset_t *set, sigset_t *oldset)
{
    (void)how;
    (void)set;
    if (oldset) {
        *oldset = 0;
    }
    return 0;
}

int sigismember(const sigset_t *set, int sig)
{
    if (!set) {
        return 0;
    }
    return (*set & ((sigset_t)1 << (sig & 63))) != 0;
}

int sigpending(sigset_t *set)
{
    if (set) {
        *set = 0;
    }
    return 0;
}

int sigwait(const sigset_t *set, int *sig)
{
    (void)set;
    (void)sig;
    errno = EAGAIN;
    return -1;
}

int nanosleep(const struct timespec *req, struct timespec *rem)
{
    long ms = 0;
    if (rem) {
        rem->tv_sec = 0;
        rem->tv_nsec = 0;
    }
    if (req) {
        ms = (long)req->tv_sec * 1000 + req->tv_nsec / 1000000;
    }
    if (ms > 0) {
        lumina_syscall(SYS_SLEEP, ms, 0, 0, 0);
    }
    return 0;
}
