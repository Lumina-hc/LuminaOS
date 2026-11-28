






#ifndef LUMINA_COMPAT_SIGNAL_H
#define LUMINA_COMPAT_SIGNAL_H

#include <stddef.h>
#include <time.h>

typedef unsigned long sigset_t;
typedef struct { int si_signo; int si_code; int si_errno; } siginfo_t;

#define NSIG 64

#define SIGPIPE 13

#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2

#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)

int sigemptyset(sigset_t *set);
int sigaddset(sigset_t *set, int sig);
int sigismember(const sigset_t *set, int sig);
int sigpending(sigset_t *set);
int sigwait(const sigset_t *set, int *sig);
int sigprocmask(int how, const sigset_t *set, sigset_t *oldset);


int nanosleep(const struct timespec *req, struct timespec *rem);

#endif
