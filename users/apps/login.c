#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define SCR_W 960
#define SCR_H 540
#define PW 440
#define PH 320

#define SYSCALL_SCREEN_W 8
#define SYSCALL_SCREEN_H 9
#define SYSCALL_MOUSE_X 12
#define SYSCALL_MOUSE_Y 13
#define SYSCALL_MOUSE_L 14
#define SYSCALL_SESSION 52
#define SYSCALL_AUTH 53

static ui_t ui;
static char user[17];
static char pass[17];
static int user_len;
static int pass_len;
static int focus;
static int hover;
static const char *err;

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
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

static void backdrop(void)
{
    Uint32 top = 0x0014203C;
    Uint32 bot = 0x000C1526;
    for (int y = 0; y < SCR_H; y++)
        ui_fill(&ui, 0, y, SCR_W, 1, mix(top, bot, y * 100 / SCR_H));

    int cx = 200, cy = 120, r = 130;
    for (int y = -r; y <= r; y += 4) {
        int span = r * r - y * y;
        if (span <= 0) continue;
        int half = 0;
        while ((half + 1) * (half + 1) <= span) half++;
        ui_fill(&ui, cx - half, cy + y, half * 2, 4, 0x001A3A5E);
    }
}

static int panel_x(void) { return (SCR_W - PW) / 2; }
static int panel_y(void) { return (SCR_H - PH) / 2; }

static void render(void)
{
    backdrop();

    int px = panel_x(), py = panel_y();
    ui_fill(&ui, px, py, PW, PH, 0x00101823);
    ui_border(&ui, px, py, PW, PH, 0x002A3547);
    ui_fill(&ui, px, py, PW, 3, UI_ACCENT);

    ui_text(&ui, px + (PW - ui_text_w("LuminaOS", 1)) / 2, py + 24, "LuminaOS",
            UI_TEXT, 1);
    ui_text(&ui, px + (PW - ui_text_w("Sign in to continue", 1)) / 2, py + 56,
            "Sign in to continue", UI_TEXT_DIM, 1);

    ui_text(&ui, px + 44, py + 92, "User", UI_TEXT_DIM, 1);
    ui_text(&ui, px + 44, py + 156, "Password", UI_TEXT_DIM, 1);

    ui_field(&ui, px + 44, py + 114, PW - 88, 30, user, 0, focus == 0);
    ui_field(&ui, px + 44, py + 178, PW - 88, 30, pass, 1, focus == 1);

    ui_small_button(&ui, px + 44, py + 232, 170, 34, "Continue as guest", 0, hover == 0);
    ui_small_button(&ui, px + PW - 44 - 130, py + 232, 130, 34, "Login", 1, hover == 1);

    if (err)
        ui_text_half(&ui, px + 44, py + 272, err, 0x00FF6B6B);

    ui_text_half(&ui, px + (PW - ui_text_w_half("Tab: switch    Enter: sign in    Esc: guest")) / 2,
                 py + 292, "Tab: switch    Enter: sign in    Esc: guest", UI_TEXT_DIM);

    ui_present(&ui);
}

static void submit(void)
{
    if (!user_len || !pass_len) {
        err = "Enter user and password";
        return;
    }
    long r = syscall5((long)SYSCALL_AUTH, 1L, (long)user, (long)pass, 0L);
    if (r == 1) {
        syscall5((long)SYSCALL_SESSION, 1L, (long)user, 0L, 0L);
        app_exit();
    }
    err = "Login failed";
}

void _start(void)
{
    if (!ui_open(&ui, "@bg", SCR_W, SCR_H))
        app_exit();

    int prev_click = 0;
    render();

    for (;;) {
        int dirty = 0;
        int gw = (int)syscall5((long)SYSCALL_SCREEN_W, 0L, 0L, 0L, 0L);
        int gh = (int)syscall5((long)SYSCALL_SCREEN_H, 0L, 0L, 0L, 0L);
        int mx = (int)syscall5((long)SYSCALL_MOUSE_X, 0L, 0L, 0L, 0L);
        int my = (int)syscall5((long)SYSCALL_MOUSE_Y, 0L, 0L, 0L, 0L);
        if (gw > 0 && gh > 0) {
            mx = mx * SCR_W / gw;
            my = my * SCR_H / gh;
        }

        int h = -2;
        int px = panel_x(), py = panel_y();
        if (ui_hit(mx, my, px + 44, py + 114, PW - 88, 30)) h = 2;
        else if (ui_hit(mx, my, px + 44, py + 178, PW - 88, 30)) h = 3;
        else if (ui_hit(mx, my, px + 44, py + 232, 170, 34)) h = 0;
        else if (ui_hit(mx, my, px + PW - 44 - 130, py + 232, 130, 34)) h = 1;
        if (h != hover) { hover = h; dirty = 1; }

        int click = (int)syscall5((long)SYSCALL_MOUSE_L, 0L, 0L, 0L, 0L);
        if (click && !prev_click) {
            if (hover == 2) { focus = 0; dirty = 1; }
            else if (hover == 3) { focus = 1; dirty = 1; }
            else if (hover == 1) { submit(); dirty = 1; }
            else if (hover == 0) {
                syscall5((long)SYSCALL_SESSION, 2L, 0L, 0L, 0L);
                app_exit();
            }
        }
        prev_click = click;

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type != SDL_EVENT_KEY_DOWN)
                continue;
            int k = (int)e.key.key;
            dirty = 1;
            if (k == 27) {
                syscall5((long)SYSCALL_SESSION, 2L, 0L, 0L, 0L);
                app_exit();
            } else if (k == 9) {
                focus = focus ? 0 : 1;
            } else if (k == 10 || k == 13) {
                submit();
            } else if (k == 8) {
                if (focus == 0) { if (user_len) user[--user_len] = '\0'; }
                else { if (pass_len) pass[--pass_len] = '\0'; }
            } else if (k >= 32 && k < 127) {
                if (focus == 0) {
                    if (user_len < 16) { user[user_len++] = (char)k; user[user_len] = '\0'; }
                } else {
                    if (pass_len < 16) { pass[pass_len++] = (char)k; pass[pass_len] = '\0'; }
                }
            }
        }

        if (dirty)
            render();
        SDL_Delay(20);
    }
}
