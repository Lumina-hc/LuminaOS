#include <kernel/syscall.h>
#include <kernel/gfx.h>
#include <kernel/keyboard.h>
#include <kernel/mouse.h>
#include <kernel/fat16.h>
#include <kernel/idt.h>
#include <kernel/pmm.h>
#include <kernel/heap.h>
#include <kernel/desktop.h>
#include <kernel/system.h>
#include <kernel/sched.h>
#include <kernel/timer.h>
#include <kernel/isr.h>
#include <kernel/proc.h>
#include <kernel/pipe.h>
#include <kernel/wayland.h>
#include <kernel/tty.h>
#include <kernel/io.h>
#include <kernel/auth.h>
#include <kernel/config.h>
#include <kernel/i18n.h>
#include <kernel/time.h>
#include <stdint.h>

extern void syscall_asm(void);
extern void kernel_resume(void);

static long sc_exit(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    proc_t* p = proc_current();
    if (p) p->state = PROC_ZOMBIE;
    kernel_resume();
    return 0;
}

static int gfx_allowed(void)
{
    proc_t* fg = desktop_foreground();
    proc_t* cur = proc_current();
    if (!fg) return 1;
    return cur == fg;
}

static long sc_putpixel(long x, long y, long color, long d)
{
    (void)d;
    if (!gfx_allowed()) return 0;
    gfx_begin();
    gfx_putpixel(x, y, (uint32_t)color);
    return 0;
}

static long sc_fill_rect(long x, long y, long w, long color)
{
    int h = (w >> 16) & 0xFFFF;
    w &= 0xFFFF;
    if (!gfx_allowed()) return 0;
    gfx_begin();
    gfx_fill_rect(x, y, w, h, (uint32_t)color);
    return 0;
}

static long sc_draw_rect(long x, long y, long w, long color)
{
    int h = (w >> 16) & 0xFFFF;
    w &= 0xFFFF;
    if (!gfx_allowed()) return 0;
    gfx_begin();
    gfx_draw_rect(x, y, w, h, (uint32_t)color);
    return 0;
}

static long sc_draw_char(long x, long y, long color, long d)
{
    if (!gfx_allowed()) return 0;
    gfx_begin();
    gfx_draw_char(x, y, (char)d, (uint32_t)color, GFX_TRANSPARENT);
    return 0;
}

static long sc_draw_text(long x, long y, long p, long d)
{
    if (!gfx_allowed()) return 0;
    gfx_begin();
    gfx_draw_text(x, y, (const char*)(uintptr_t)p, (uint32_t)d, GFX_TRANSPARENT);
    return 0;
}

static long sc_gfx_clear(long color, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    if (!gfx_allowed()) return 0;
    gfx_begin();
    gfx_clear((uint32_t)color);
    return 0;
}

static long sc_gfx_flush(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (!gfx_allowed()) return 0;
    gfx_flush();
    return 0;
}

static long sc_gfx_w(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return gfx_width();
}

static long sc_gfx_h(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return gfx_height();
}

static long sc_getchar(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (proc_current() != desktop_foreground()) return -1;
    return keyboard_getchar();
}

static long sc_getchar_nb(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (proc_current() != desktop_foreground()) return -1;
    return keyboard_getchar_nonblock();
}

static long sc_mouse_x(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return mouse_x();
}
static long sc_mouse_y(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return mouse_y();
}

static long sc_mouse_l(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return mouse_left();
}

static long sc_mouse_r(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return mouse_right();
}

static int sc_point_in(int px, int py, int x, int y, int w, int h)
{
    return px >= x && px < x + w && py >= y && py < y + h;
}

static int sc_over_close(void)
{
    win_info_t wi;
    desktop_win_info(&wi);
    return sc_point_in(mouse_x(), mouse_y(), wi.close_x, wi.close_y, wi.close_w, wi.close_h);
}

static int sc_over_minimize(void)
{
    win_info_t wi;
    desktop_win_info(&wi);
    return sc_point_in(mouse_x(), mouse_y(), wi.min_x, wi.min_y, wi.min_w, wi.min_h);
}

static int sc_on_window_control(void)
{
    return sc_over_close() || sc_over_minimize();
}

static long sc_mouse_click(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (!mouse_click_peek())
        return 0;
    if (sc_on_window_control())
        return 0;
    return mouse_click_consume();
}

static long sc_file_read(long a, long b, long c, long d)
{
    (void)d;
    uint32_t sz;
    static uint8_t buf[4096];
    if (fat16_read_file((const char*)(uintptr_t)a, buf, sizeof(buf), &sz) != 0)
        return -1;
    if (sz > (uint32_t)c) sz = c;
    for (uint32_t i = 0; i < sz; i++)
        ((uint8_t*)(uintptr_t)b)[i] = buf[i];
    return (int)sz;
}

static long sc_file_write(long a, long b, long c, long d)
{
    (void)d;
    return fat16_write_file((const char*)(uintptr_t)a, (const uint8_t*)(uintptr_t)b, (uint32_t)c);
}

static long sc_file_list(long a, long b, long c, long d)
{
    (void)b; (void)d;
    fat16_entry_t entries[64];
    int count = 0;
    if (fat16_list_dir(entries, 64, &count) != 0) return -1;
    dir_entry_t* out = (dir_entry_t*)(uintptr_t)a;
    int max = c / (int)sizeof(dir_entry_t);
    int n = 0;
    for (int i = 0; i < count && n < max; i++) {
        int len = 0;
        for (int j = 0; j < 8 && entries[i].name[j] != ' '; j++)
            out[n].name[len++] = entries[i].name[j];
        if (entries[i].name[8] != ' ') {
            out[n].name[len++] = '.';
            for (int j = 8; j < 11 && entries[i].name[j] != ' '; j++)
                out[n].name[len++] = entries[i].name[j];
        }
        while (len < 12) out[n].name[len++] = ' ';
        out[n].attr = entries[i].attr;
        out[n].pad = 0;
        out[n].size = entries[i].size;
        n++;
    }
    return n;
}

static long sc_win_info(long a, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    win_info_t* info = (win_info_t*)(uintptr_t)a;
    if (!info) return -1;
    desktop_win_info(info);
    return 0;
}

static long sc_sysinfo(long a, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    sysinfo_t* info = (sysinfo_t*)(uintptr_t)a;
    if (!info) return -1;
    info->mem_total_kb = PMM_MAX_PHYS / 1024;
    info->mem_free_kb = (pmm_free_page_count() * PMM_PAGE_SIZE) / 1024;
    info->mem_used_kb = (pmm_used_page_count() * PMM_PAGE_SIZE) / 1024;
    info->heap_free_kb = heap_free_bytes() / 1024;
    info->heap_used_kb = heap_used_bytes() / 1024;
    return 0;
}



static long sc_get_ticks(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    return (long)timer_ticks();
}

static long sc_win_should_close(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (proc_current() != desktop_foreground()) return 0;
    if (keyboard_peek() == 27) {
        keyboard_getchar_nonblock();
        return 1;
    }
    if (mouse_click_peek() && sc_over_close()) {
        mouse_click_consume();
        return 1;
    }
    return 0;
}

static long sc_win_minimized(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (proc_current() != desktop_foreground()) return 0;
    if (mouse_click_peek() && sc_over_minimize()) {
        mouse_click_consume();
        return 1;
    }
    return 0;
}

static long sc_sleep(long ms, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    proc_t* p = proc_current();
    if (p) {
        p->sleep_until = timer_ticks() + (ms < 0 ? 0 : (uint32_t)ms);
        p->state = PROC_SLEEPING;
        p->has_ctx = 1;
    }
    kernel_resume();
    return 0;
}

static char g_open_file[64];
static int g_has_open_file = 0;

static long sc_open_file(long a, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    const char* src = (const char*)(uintptr_t)a;
    int i = 0;
    while (src[i] && i < (int)sizeof(g_open_file) - 1) {
        g_open_file[i] = src[i];
        i++;
    }
    g_open_file[i] = '\0';
    g_has_open_file = 1;
    return 0;
}

static long sc_get_open_file(long a, long b, long c, long d)
{
    (void)b; (void)d;
    if (!g_has_open_file) return 0;
    char* dst = (char*)(uintptr_t)a;
    int i = 0;
    while (g_open_file[i] && i < c - 1) {
        dst[i] = g_open_file[i];
        i++;
    }
    dst[i] = '\0';
    g_has_open_file = 0;
    return i;
}

int syscall_pending_file(char* out, int max)
{
    if (!g_has_open_file) return 0;
    int i = 0;
    while (g_open_file[i] && i < max - 1) {
        out[i] = g_open_file[i];
        i++;
    }
    out[i] = '\0';
    return i;
}

static long sc_pipe(long a, long b, long c, long d)
{
    (void)c; (void)d;
    int* fds = (int*)(uintptr_t)a;
    return pipe_create(fds);
}
static long sc_pipe_read(long fd, long buf, long len, long d)
{
    (void)d;
    return pipe_read((int)fd, (void*)(uintptr_t)buf, (int)len);
}
static long sc_pipe_write(long fd, long buf, long len, long d)
{
    (void)d;
    return pipe_write((int)fd, (void*)(uintptr_t)buf, (int)len);
}
static long sc_close(long fd, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    return pipe_close((int)fd);
}
static long sc_spawn(long path, long name, long arg, long d)
{
    (void)d;
    char kpath[64];
    char kname[32];
    const char* up = (const char*)(uintptr_t)path;
    const char* un = (const char*)(uintptr_t)name;
    int i = 0;
    if (!up) return -1;
    while (up[i] && i < (int)sizeof(kpath) - 1) { kpath[i] = up[i]; i++; }
    kpath[i] = '\0';
    i = 0;
    if (un) { while (un[i] && i < (int)sizeof(kname) - 1) { kname[i] = un[i]; i++; } }
    kname[i] = '\0';
    proc_t* p = proc_spawn(kpath, kname, (int)arg);
    if (!p) return -1;
    return p->pid;
}
static long sc_getarg(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    proc_t* p = proc_current();
    if (!p) return 0;
    return p->arg;
}
static long sc_getpid(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    proc_t* p = proc_current();
    if (!p) return 0;
    return p->pid;
}
static long sc_wait(long pid, long code, long c, long d)
{
    (void)c; (void)d;
    (void)pid; (void)code;

    return 0;
}
static long sc_list_procs(long a, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    (void)a;
    return proc_count();
}
static long sc_yield(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    proc_t* p = proc_current();
    if (p) {
        p->state = PROC_READY;
        p->has_ctx = 1;
    }
    kernel_resume();
    return 0;
}
static long sc_cursor(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    if (!gfx_allowed()) return 0;
    gfx_cursor_show(mouse_x(), mouse_y());
    return 0;
}

static long sc_wl_connect(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    proc_t* p = proc_current();
    if (!p) return -1;
    return wl_connect(p->pid);
}

static long sc_debug(long a, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    if (a) {
        debug_puts((const char*)a);
    }
    return 0;
}

static long sc_desktop_run(long a, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    if (!a) return -1;
    char buf[16];
    const char* src = (const char*)(uintptr_t)a;
    int i = 0;
    while (src[i] && i < (int)sizeof(buf) - 1) { buf[i] = src[i]; i++; }
    buf[i] = '\0';
    desktop_launch(buf);
    return 0;
}

static long sc_session(long a, long b, long c, long d)
{
    (void)d;
    if (a == 4) {
        char* out = (char*)(uintptr_t)b;
        int max = (int)c;
        const char* src = desktop_session_user();
        if (!out || max <= 0) return 0;
        int i = 0;
        if (src) {
            while (src[i] && i < max - 1) { out[i] = src[i]; i++; }
        }
        out[i] = '\0';
        return i;
    }
    const char* name = (const char*)(uintptr_t)b;
    char buf[16];
    int i = 0;
    if (name) {
        while (name[i] && i < (int)sizeof(buf) - 1) { buf[i] = name[i]; i++; }
    }
    buf[i] = '\0';
    desktop_session_result((int)a, buf);
    return 0;
}

static long sc_auth(long a, long b, long c, long d)
{
    (void)d;
    const char* user = (const char*)(uintptr_t)b;
    const char* pass = (const char*)(uintptr_t)c;

    if (a == 1) {
        if (!user || !pass) return 0;
        return auth_check(user, pass) ? 1 : 0;
    }
    if (a == 2) {
        if (!user || !pass) return -1;
        return auth_register(user, pass);
    }
    if (a == 3)
        return auth_has_users() ? 1 : 0;
    if (a == 4)
        return auth_exists(user) ? 1 : 0;
    return -1;
}

static long sc_conf(long a, long b, long c, long d)
{
    (void)c; (void)d;
    if (a == 1)
        return config_lang();
    if (a == 2) {
        config_set_lang((int)b);
        i18n_set_lang((int)b);
        return 0;
    }
    if (a == 3) {
        config_set_tz((int)b);
        time_set_tz_offset((int)b);
        return 0;
    }
    if (a == 4) {
        config_mark_done();
        return config_save();
    }
    if (a == 5)
        return config_tz();
    if (a == 6)
        return config_done() ? 1 : 0;
    return -1;
}

static long sc_reboot(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    system_reboot();
    return 0;
}

static long sc_halt(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;
    system_halt();
    return 0;
}

static long sc_rtc(long a, long b, long c, long d)
{
    (void)a; (void)b; (void)c; (void)d;

    uint32_t guard = 0;
    outb(0x70, 0x0A);
    while ((inb(0x71) & 0x80) && guard++ < 1000000) {}

    outb(0x70, 0x00); int sec = inb(0x71);
    outb(0x70, 0x02); int min = inb(0x71);
    outb(0x70, 0x04); int hour = inb(0x71);
    outb(0x70, 0x0B); uint8_t regB = inb(0x71);

    int pm = 0;
    if (!(regB & 0x02) && (hour & 0x80)) { pm = 1; hour &= 0x7F; }
    if (!(regB & 0x04)) {
        sec = (sec & 0x0F) + ((sec >> 4) * 10);
        min = (min & 0x0F) + ((min >> 4) * 10);
        hour = (hour & 0x0F) + ((hour >> 4) * 10);
    }
    if (!(regB & 0x02)) {
        if (pm && hour < 12) hour += 12;
        if (!pm && hour == 12) hour = 0;
    }
    if (sec < 0 || sec > 59) sec = 0;
    if (min < 0 || min > 59) min = 0;
    if (hour < 0 || hour > 23) hour = 0;

    return (long)(((uint32_t)hour << 16) | ((uint32_t)min << 8) | (uint32_t)sec);
}

static long sc_wl_send(long cid, long buf, long len, long d)
{
    (void)d;
    return wl_send((int)cid, (const void*)buf, (uint32_t)len);
}

static long sc_wl_recv(long cid, long buf, long len, long d)
{
    (void)d;
    return wl_recv((int)cid, (void*)buf, (uint32_t)len);
}

static long sc_wl_send_fd(long cid, long fd, long b, long c)
{
    (void)b; (void)c;
    return wl_send_fd((int)cid, (int)fd);
}

static long sc_wl_shm_alloc(long cid, long size, long b, long c)
{
    (void)b; (void)c;
    return wl_shm_alloc((int)cid, (uint32_t)size);
}

static long sc_wl_shm_map(long cid, long fd, long b, long c)
{
    (void)b; (void)c;
    return (long)wl_shm_map((int)cid, (int)fd);
}

static long sc_wl_disconnect(long cid, long b, long c, long d)
{
    (void)b; (void)c; (void)d;
    wl_disconnect((int)cid);
    return 0;
}

typedef long (*sc_fn_t)(long, long, long, long);

static const sc_fn_t syscall_table[SYSCALL_COUNT] = {
    [SYSCALL_EXIT]       = sc_exit,
    [SYSCALL_PUTPIXEL]   = sc_putpixel,
    [SYSCALL_FILL_RECT]  = sc_fill_rect,
    [SYSCALL_DRAW_RECT]  = sc_draw_rect,
    [SYSCALL_DRAW_CHAR]  = sc_draw_char,
    [SYSCALL_DRAW_TEXT]  = sc_draw_text,
    [SYSCALL_GFX_CLEAR]  = sc_gfx_clear,
    [SYSCALL_GFX_FLUSH]  = sc_gfx_flush,
    [SYSCALL_GFX_W]      = sc_gfx_w,
    [SYSCALL_GFX_H]      = sc_gfx_h,
    [SYSCALL_GETCHAR]    = sc_getchar,
    [SYSCALL_GETCHAR_NB] = sc_getchar_nb,
    [SYSCALL_MOUSE_X]    = sc_mouse_x,
    [SYSCALL_MOUSE_Y]    = sc_mouse_y,
    [SYSCALL_MOUSE_L]    = sc_mouse_l,
    [SYSCALL_MOUSE_R]    = sc_mouse_r,
    [SYSCALL_MOUSE_CLICK]= sc_mouse_click,
    [SYSCALL_FILE_READ]  = sc_file_read,
    [SYSCALL_FILE_WRITE] = sc_file_write,
    [SYSCALL_FILE_LIST]  = sc_file_list,
    [SYSCALL_SLEEP]      = sc_sleep,
    [SYSCALL_CURSOR]     = sc_cursor,
    [SYSCALL_WIN_INFO]   = sc_win_info,
    [SYSCALL_SYSINFO]    = sc_sysinfo,
    [SYSCALL_GET_TICKS]  = sc_get_ticks,
    [SYSCALL_WIN_SHOULD_CLOSE] = sc_win_should_close,
    [SYSCALL_OPEN_FILE] = sc_open_file,
    [SYSCALL_GET_OPEN_FILE] = sc_get_open_file,
    [SYSCALL_WIN_MINIMIZED] = sc_win_minimized,
    [SYSCALL_PIPE]           = sc_pipe,
    [SYSCALL_PIPE_READ]      = sc_pipe_read,
    [SYSCALL_PIPE_WRITE]     = sc_pipe_write,
    [SYSCALL_CLOSE]          = sc_close,
    [SYSCALL_SPAWN]          = sc_spawn,
    [SYSCALL_GETARG]         = sc_getarg,
    [SYSCALL_GETPID]         = sc_getpid,
    [SYSCALL_WAIT]           = sc_wait,
    [SYSCALL_LIST_PROCS]     = sc_list_procs,
    [SYSCALL_YIELD]          = sc_yield,
    [SYSCALL_WL_CONNECT]     = sc_wl_connect,
    [SYSCALL_WL_SEND]        = sc_wl_send,
    [SYSCALL_WL_RECV]        = sc_wl_recv,
    [SYSCALL_WL_SEND_FD]     = sc_wl_send_fd,
    [SYSCALL_WL_SHM_ALLOC]   = sc_wl_shm_alloc,
    [SYSCALL_WL_SHM_MAP]     = sc_wl_shm_map,
    [SYSCALL_WL_DISCONNECT]  = sc_wl_disconnect,
    [SYSCALL_DEBUG]          = sc_debug,
    [SYSCALL_DESKTOP_RUN]    = sc_desktop_run,
    [SYSCALL_REBOOT]         = sc_reboot,
    [SYSCALL_HALT]           = sc_halt,
    [SYSCALL_RTC]            = sc_rtc,
    [SYSCALL_SESSION]        = sc_session,
    [SYSCALL_AUTH]           = sc_auth,
    [SYSCALL_CONF]           = sc_conf,
};

void syscall_init(void)
{
    idt_set_gate(0x80, (uint64_t)(uintptr_t)syscall_asm, 0x08, 0xEE);
}

long syscall_dispatch(long num, long a1, long a2, long a3, long a4)
{
    sched_note_yield();
    if (num < 0 || num >= SYSCALL_COUNT || !syscall_table[num])
        return -1;
    return syscall_table[num](a1, a2, a3, a4);
}

long syscall_asm_handler(isr_regs_t* regs)
{
    if (regs->rax == SYSCALL_MINIMIZE) {
        proc_t* p = proc_current();
        if (p) {
            p->ctx = *regs;
            p->ctx.rax = 0;
            p->ctx.rip = regs->rip;
            p->minimized = 1;
            p->has_ctx = 1;
            p->state = PROC_SUSPENDED;
        }
        kernel_resume();
        return 0;
    }
    if (regs->rax == SYSCALL_YIELD) {
        proc_t* p = proc_current();
        if (p) {
            p->ctx = *regs;
            p->ctx.rax = 0;
            p->has_ctx = 1;
            p->state = PROC_READY;
        }
        kernel_resume();
        return 0;
    }
    if (regs->rax == SYSCALL_SLEEP) {
        long ms = (long)regs->rdi;
        proc_t* p = proc_current();
        if (p) {
            p->ctx = *regs;
            p->ctx.rax = 0;
            p->has_ctx = 1;
            p->sleep_until = timer_ticks() + (ms < 0 ? 0 : (uint32_t)ms);
            p->state = PROC_SLEEPING;
        }
        kernel_resume();
        return 0;
    }
    if (regs->rax == SYSCALL_EXIT) {
        proc_t* p = proc_current();
        if (p) {
            p->state = PROC_ZOMBIE;
        }
        kernel_resume();
        return 0;
    }
    long ret = syscall_dispatch((long)regs->rax, (long)regs->rdi, (long)regs->rsi,
                               (long)regs->rdx, (long)regs->rcx);
    regs->rax = (uint64_t)ret;
    return ret;
}