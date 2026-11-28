#ifndef SYSCALL_H
#define SYSCALL_H

#include <stdint.h>

#define SYSCALL_EXIT            0
#define SYSCALL_PUTPIXEL        1
#define SYSCALL_FILL_RECT       2
#define SYSCALL_DRAW_RECT       3
#define SYSCALL_DRAW_CHAR       4
#define SYSCALL_DRAW_TEXT       5
#define SYSCALL_GFX_CLEAR       6
#define SYSCALL_GFX_FLUSH       7
#define SYSCALL_GFX_W           8
#define SYSCALL_GFX_H           9
#define SYSCALL_GETCHAR         10
#define SYSCALL_GETCHAR_NB      11
#define SYSCALL_MOUSE_X         12
#define SYSCALL_MOUSE_Y         13
#define SYSCALL_MOUSE_L         14
#define SYSCALL_MOUSE_R         15
#define SYSCALL_MOUSE_CLICK     16
#define SYSCALL_FILE_READ       17
#define SYSCALL_FILE_WRITE      18
#define SYSCALL_FILE_LIST       19
#define SYSCALL_SLEEP           20
#define SYSCALL_CURSOR          21
#define SYSCALL_WIN_INFO        22
#define SYSCALL_SYSINFO         23
#define SYSCALL_WIN_SHOULD_CLOSE 24
#define SYSCALL_OPEN_FILE       25
#define SYSCALL_GET_OPEN_FILE   26
#define SYSCALL_WIN_MINIMIZED   27
#define SYSCALL_MINIMIZE        28
#define SYSCALL_GET_TICKS       29
#define SYSCALL_PIPE            30
#define SYSCALL_PIPE_READ       31
#define SYSCALL_PIPE_WRITE      32
#define SYSCALL_CLOSE           33
#define SYSCALL_SPAWN           34
#define SYSCALL_GETARG          35
#define SYSCALL_GETPID          36
#define SYSCALL_WAIT            37
#define SYSCALL_LIST_PROCS      38
#define SYSCALL_YIELD           39
#define SYSCALL_WL_CONNECT      40
#define SYSCALL_WL_SEND         41
#define SYSCALL_WL_RECV         42
#define SYSCALL_WL_SEND_FD      43
#define SYSCALL_WL_SHM_ALLOC    44
#define SYSCALL_WL_SHM_MAP      45
#define SYSCALL_WL_DISCONNECT   46
#define SYSCALL_DEBUG           47
#define SYSCALL_DESKTOP_RUN     48
#define SYSCALL_REBOOT          49
#define SYSCALL_HALT            50
#define SYSCALL_RTC             51
#define SYSCALL_SESSION         52
#define SYSCALL_AUTH            53
#define SYSCALL_CONF            54
#define SYSCALL_COUNT           55

typedef struct {
    uint32_t mem_total_kb;
    uint32_t mem_free_kb;
    uint32_t mem_used_kb;
    uint32_t heap_free_kb;
    uint32_t heap_used_kb;
} sysinfo_t;

typedef struct {
    char name[12];
    uint8_t attr;
    uint8_t pad;
    uint32_t size;
} __attribute__((packed)) dir_entry_t;

void syscall_init(void);
long syscall_dispatch(long num, long a1, long a2, long a3, long a4);
int syscall_pending_file(char* out, int max);

#endif
