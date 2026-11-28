#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define SCR_W 960
#define SCR_H 540
#define TB_H 20
#define CELL_X 68
#define CELL_Y 50
#define ICON 26
#define ICON_X0 26
#define ICON_Y0 18

typedef struct {
    const char *label;
    const char *elf;
    Uint32 color;
    int action;
} icon_t;

#define ACT_APP 0
#define ACT_REBOOT 1
#define ACT_HALT 2

static const icon_t icons[] = {
    { "Files",    "FILES.ELF",   0x004C9DFF, ACT_APP },
    { "Notepad",  "NOTEPAD.ELF", 0x0046D08A, ACT_APP },
    { "About",    "ABOUT.ELF",   0x00F0A03C, ACT_APP },
    { "System",   "SYSTEM.ELF",  0x009B8CFF, ACT_APP },
    { "Terminal", "TERMINAL.ELF",0x002FC9A8, ACT_APP },
    { "Reboot",   0,             0x00E05A5A, ACT_REBOOT },
    { "Shutdown", 0,             0x008A93A6, ACT_HALT },
};

#define ICON_COUNT (int)(sizeof(icons) / sizeof(icons[0]))

static ui_t ui;
static int hover = -1;

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static int icon_x(int i) { return ICON_X0 + (i % 3) * CELL_X; }
static int icon_y(int i) { return ICON_Y0 + (i / 3) * CELL_Y; }

static void clock_text(char *out)
{
    unsigned long v = (unsigned long)syscall5(51L, 0, 0, 0, 0);
    unsigned long hh = (v >> 16) & 0xFF;
    unsigned long mm = (v >> 8) & 0xFF;
    out[0] = (char)('0' + hh / 10);
    out[1] = (char)('0' + hh % 10);
    out[2] = ':';
    out[3] = (char)('0' + mm / 10);
    out[4] = (char)('0' + mm % 10);
    out[5] = '\0';
}

static Uint32 mix(Uint32 a, Uint32 b, int t)
{
    int ar = (a >> 16) & 0xFF, ag = (a >> 8) & 0xFF, ab = a & 0xFF;
    int br = (b >> 16) & 0xFF, bg = (b >> 8) & 0xFF, bb = b & 0xFF;
    int r = ar + (br - ar) * t / 100;
    int g = ag + (bg - ag) * t / 100;
    int bl = ab + (bb - ab) * t / 100;
    return (Uint32)((r << 16) | (g << 8) | bl);
}

static void wallpaper(void)
{
    Uint32 top = 0x0014203C;
    Uint32 mid = 0x001B2B52;
    Uint32 bot = 0x000C1526;
    for (int y = 0; y < SCR_H; y++) {
        int t = y * 100 / SCR_H;
        Uint32 c = t < 55 ? mix(top, mid, t * 100 / 55) : mix(mid, bot, (t - 55) * 100 / 45);
        ui_fill(&ui, 0, y, SCR_W, 1, c);
    }

    int cx = SCR_W - 150, cy = 96, r = 96;
    Uint32 rim = 0x001A2A48;
    Uint32 core = 0x00264974;
    for (int y = -r; y <= r; y += 2) {
        int span = r * r - y * y;
        if (span <= 0) continue;
        int half = 0;
        while ((half + 1) * (half + 1) <= span) half++;
        Uint32 c = mix(rim, core, half * 100 / r);
        ui_fill(&ui, cx - half, cy + y, half * 2, 2, c);
    }
}

static void draw_icon(int i)
{
    int x = icon_x(i), y = icon_y(i);
    int hot = (i == hover);
    Uint32 edge = hot ? UI_ACCENT : 0x0033425E;
    ui_fill(&ui, x, y, ICON, ICON, hot ? 0x00303C58 : 0x00243048);
    ui_border(&ui, x, y, ICON, ICON, edge);
    ui_fill(&ui, x + 1, y + 1, ICON - 2, 2, icons[i].color);
    ui_fill(&ui, x + 3, y + 5, ICON - 6, ICON - 8, icons[i].color);
    ui_fill(&ui, x + 4, y + 6, ICON - 8, 1, 0x00FFFFFF);

    int tw = ui_text_w_half(icons[i].label);
    ui_text_half(&ui, x + (ICON - tw) / 2, y + ICON + 3, icons[i].label,
                 hot ? UI_ACCENT_HI : UI_TEXT);
}

static void draw_taskbar(void)
{
    int y = SCR_H - TB_H;
    ui_fill(&ui, 0, y, SCR_W, TB_H, 0x00161B26);
    ui_fill(&ui, 0, y, SCR_W, 1, 0x00202A3C);
    ui_fill(&ui, 8, y + 6, 6, 6, UI_ACCENT);
    char who[20];
    who[0] = '\0';
    if (syscall5(52L, 4L, (long)who, 20L, 0L) <= 0 || who[0] == '\0') {
        who[0] = 'G'; who[1] = 'u'; who[2] = 'e'; who[3] = 's'; who[4] = 't';
        who[5] = '\0';
    }
    ui_text_half(&ui, 21, y + 6, who, UI_TEXT);

    char clk[8];
    clock_text(clk);
    int tw = ui_text_w_half(clk);
    ui_text_half(&ui, SCR_W - tw - 12, y + 6, clk, UI_TEXT_DIM);
}

static void render(void)
{
    wallpaper();
    for (int i = 0; i < ICON_COUNT; i++)
        draw_icon(i);
    draw_taskbar();
}

static void launch(int i)
{
    if (icons[i].action == ACT_REBOOT)
        syscall5(49L, 0, 0, 0, 0);
    if (icons[i].action == ACT_HALT)
        syscall5(50L, 0, 0, 0, 0);
    if (icons[i].action == ACT_APP)
        syscall5(48L, (long)icons[i].elf, 0, 0, 0);
}

void _start(void)
{
    if (!ui_open(&ui, "@bg", SCR_W, SCR_H))
        app_exit();

    render();
    ui_present(&ui);

    int last_sec = -1;
    int prev_click = 0;
    for (;;) {
        int dirty = 0;

        int gw = (int)syscall5(8L, 0, 0, 0, 0);
        int gh = (int)syscall5(9L, 0, 0, 0, 0);
        int mx = (int)syscall5(12L, 0, 0, 0, 0);
        int my = (int)syscall5(13L, 0, 0, 0, 0);
        if (gw > 0 && gh > 0 && (gw != SCR_W || gh != SCR_H)) {
            mx = mx * SCR_W / gw;
            my = my * SCR_H / gh;
        }

        int h = -1;
        for (int i = 0; i < ICON_COUNT; i++) {
            int ix = icon_x(i), iy = icon_y(i);
            if (mx >= ix && mx < ix + ICON && my >= iy && my < iy + ICON + 10) { h = i; break; }
        }
        if (h != hover) { hover = h; dirty = 1; }

        int click = (int)syscall5(14L, 0, 0, 0, 0);
        if (click && !prev_click && hover >= 0) {
            launch(hover);
            dirty = 1;
        }
        prev_click = click;

        unsigned long t = (unsigned long)syscall5(29L, 0, 0, 0, 0);
        int sec = (int)(t / 1000);
        if (sec != last_sec) { last_sec = sec; dirty = 1; }

        if (dirty) {
            render();
            ui_present(&ui);
        }
        SDL_Delay(30);
    }
}
