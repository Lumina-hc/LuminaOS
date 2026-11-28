#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define NOTE_FILE "NOTES.TXT"
#define BUF_MAX 4096
#define NP_W 660
#define NP_H 440

static char buf[BUF_MAX];
static int len;
static char status[48];

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static void status_set(const char *s)
{
    int i = 0;
    while (s[i] && i < 47) { status[i] = s[i]; i++; }
    status[i] = '\0';
}

static void load(void)
{
    int n = file_read(NOTE_FILE, buf, BUF_MAX - 1);
    if (n <= 0) {
        len = 0;
        buf[0] = '\0';
        status_set("new file");
        return;
    }
    len = n;
    buf[len] = '\0';
    status_set("loaded");
}

static void save(void)
{
    int n = file_write(NOTE_FILE, buf, len);
    status_set(n < 0 ? "save failed" : "saved");
}

static void render(ui_t *u)
{
    ui_fill(u, 0, 0, u->w, u->h, UI_BG);
    ui_fill(u, 0, 0, u->w, 34, UI_PANEL_HI);
    ui_border(u, 0, 0, u->w, u->h, UI_BORDER);
    ui_text(u, 12, 9, "Notepad", UI_TEXT, 1);
    ui_text(u, u->w - 150, 9, NOTE_FILE, UI_ACCENT, 1);

    ui_fill(u, 8, 42, u->w - 16, u->h - 84, UI_PANEL);
    ui_border(u, 8, 42, u->w - 16, u->h - 84, UI_BORDER);

    int x = 20, y = 54;
    int line = 0, col = 0;
    int cx = x, cy = y;
    for (int i = 0; i < len; i++) {
        char c = buf[i];
        if (c == '\n') {
            line++;
            col = 0;
            x = 20;
            y += 18;
            cx = x;
            cy = y;
        } else {
            char t[2];
            t[0] = c;
            t[1] = '\0';
            ui_text(u, x, y, t, UI_TEXT, 1);
            x += 8;
            col++;
            cx = x;
            cy = y;
        }
        if (y > u->h - 60) break;
    }
    ui_fill(u, cx, cy, 2, 14, UI_ACCENT);

    ui_text(u, 12, u->h - 28, status, UI_TEXT_DIM, 1);
    ui_text(u, u->w - 240, u->h - 28, "Ctrl+S save   Esc exit", UI_ACCENT, 1);
}

void _start(void)
{
    ui_t ui;
    if (!ui_open(&ui, "Notepad", NP_W, NP_H))
        app_exit();

    load();
    render(&ui);
    ui_present(&ui);

    for (;;) {
        int dirty = 0;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT)
                app_exit();
            if (e.type == SDL_EVENT_KEY_DOWN) {
                SDL_Keycode k = e.key.key;
                int ctrl = (e.key.mod & SDL_KMOD_CTRL) != 0;
                if (k == SDLK_ESCAPE) {
                    app_exit();
                } else if (k == SDLK_S && ctrl) {
                    save();
                    dirty = 1;
                } else if (k == SDLK_BACKSPACE) {
                    if (len > 0) { len--; buf[len] = '\0'; }
                    status_set("editing");
                    dirty = 1;
                } else if (k == SDLK_RETURN) {
                    if (len < BUF_MAX - 2) { buf[len++] = '\n'; buf[len] = '\0'; }
                    dirty = 1;
                } else if (k >= 32 && k < 127) {
                    if (len < BUF_MAX - 2) { buf[len++] = (char)k; buf[len] = '\0'; }
                    status_set("editing");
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
