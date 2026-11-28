#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define SYS_W 540
#define SYS_H 380

static sysinfo_t si;
static unsigned long ticks_h;

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static void sample(void)
{
    sys_sysinfo(&si);
    unsigned long t = (unsigned long)syscall5(29L, 0, 0, 0, 0);
    ticks_h = t / 3600;
}

static void numstr(unsigned long v, char *out)
{
    char d[24];
    int n = 0;
    if (v == 0) d[n++] = '0';
    while (v && n < 23) { d[n++] = (char)('0' + (v % 10)); v /= 10; }
    int p = 0;
    while (n > 0) out[p++] = d[--n];
    out[p] = '\0';
}

static void row(ui_t *u, int y, const char *label, unsigned long v, const char *unit)
{
    char num[24];
    char line[48];
    numstr(v, num);
    int p = 0;
    while (num[p]) { line[p] = num[p]; p++; }
    int q = 0;
    while (unit[q] && p < 47) { line[p++] = unit[q++]; }
    line[p] = '\0';
    ui_text(u, 40, y, label, UI_TEXT_DIM, 1);
    ui_text(u, 260, y, line, UI_TEXT, 1);
}

static void bar(ui_t *u, int y, const char *label, unsigned long used, unsigned long total)
{
    ui_text(u, 40, y, label, UI_TEXT_DIM, 1);
    int bw = 300, bh = 14;
    ui_fill(u, 180, y + 1, bw, bh, UI_PANEL_HI);
    ui_border(u, 180, y + 1, bw, bh, UI_BORDER);
    unsigned long frac = total ? (used * 100 / total) : 0;
    int fill = (int)(frac * bw / 100);
    if (fill > bw) fill = bw;
    ui_fill(u, 181, y + 2, fill > 1 ? fill - 1 : 0, bh - 2, UI_ACCENT);
    char num[24];
    char line[32];
    numstr(frac, num);
    int p = 0;
    while (num[p]) { line[p] = num[p]; p++; }
    line[p++] = '%';
    line[p] = '\0';
    ui_text(u, 490, y, line, UI_TEXT, 1);
}

static void render(ui_t *u)
{
    ui_fill(u, 0, 0, u->w, u->h, UI_BG);
    ui_fill(u, 0, 0, u->w, 34, UI_PANEL_HI);
    ui_border(u, 0, 0, u->w, u->h, UI_BORDER);
    ui_text(u, 12, 9, "System", UI_TEXT, 1);
    ui_text(u, u->w - 160, 9, "LuminaOS 0.7.7", UI_ACCENT, 1);

    ui_text(u, 40, 56, "Hardware and kernel", UI_TEXT, 1);

    row(u, 90, "Memory total", si.mem_total_kb, " KB");
    row(u, 112, "Memory free", si.mem_free_kb, " KB");
    row(u, 134, "Memory used", si.mem_used_kb, " KB");
    row(u, 156, "Heap free", si.heap_free_kb, " KB");
    row(u, 178, "Uptime", ticks_h, " h");

    bar(u, 216, "RAM usage", si.mem_used_kb, si.mem_total_kb);
    bar(u, 244, "Heap usage", si.heap_used_kb, (unsigned long)si.heap_used_kb + si.heap_free_kb);

    ui_text(u, 40, 292, "Architecture", UI_TEXT_DIM, 1);
    ui_text(u, 260, 292, "x86_64 (64-bit)", UI_TEXT, 1);
    ui_text(u, 40, 314, "Kernel", UI_TEXT_DIM, 1);
    ui_text(u, 260, 314, "Hybrid, cooperative", UI_TEXT, 1);

    ui_text(u, 12, u->h - 28, "R refresh   Esc exit", UI_ACCENT, 1);
}

void _start(void)
{
    ui_t ui;
    if (!ui_open(&ui, "System", SYS_W, SYS_H))
        app_exit();

    sample();
    render(&ui);
    ui_present(&ui);

    for (;;) {
        int dirty = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT)
                app_exit();
            if (e.type == SDL_EVENT_KEY_DOWN) {
                if (e.key.key == SDLK_ESCAPE)
                    app_exit();
                if (e.key.key == SDLK_R) {
                    sample();
                    dirty = 1;
                }
            }
        }
        if (dirty) {
            render(&ui);
            ui_present(&ui);
        }
        SDL_Delay(20);
    }
}
