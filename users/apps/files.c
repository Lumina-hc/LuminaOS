#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"
#include "app_libc.h"

#define FL_W 620
#define FL_H 400
#define MAX_ENTS 64

static dir_entry_t ents[MAX_ENTS];
static int count;
static int sel;

static void app_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static void reload(void)
{
    count = file_list(ents, MAX_ENTS);
    if (count < 0) count = 0;
    if (sel >= count) sel = count - 1;
    if (sel < 0) sel = 0;
}

static const char *attr_of(const dir_entry_t *e)
{
    if (e->attr & 0x10) return "DIR";
    return "FILE";
}

static void render(ui_t *u)
{
    ui_fill(u, 0, 0, u->w, u->h, UI_BG);
    ui_fill(u, 0, 0, u->w, 34, UI_PANEL_HI);
    ui_border(u, 0, 0, u->w, u->h, UI_BORDER);
    ui_text(u, 12, 9, "Files", UI_TEXT, 1);
    ui_text(u, u->w - 120, 9, "A:\\", UI_ACCENT, 1);

    ui_fill(u, 8, 42, u->w - 16, u->h - 78, UI_PANEL);
    ui_border(u, 8, 42, u->w - 16, u->h - 78, UI_BORDER);

    int y = 52;
    for (int i = 0; i < count && y < u->h - 50; i++) {
        if (i == sel) {
            ui_fill(u, 12, y - 3, u->w - 24, 20, UI_ACCENT);
            ui_text(u, 18, y, ents[i].name, 0x00181818, 1);
            ui_text(u, u->w - 120, y, attr_of(&ents[i]), 0x002A1208, 1);
        } else {
            ui_text(u, 18, y, ents[i].name, UI_TEXT, 1);
            ui_text(u, u->w - 120, y, attr_of(&ents[i]), UI_TEXT_DIM, 1);
        }
        y += 20;
    }

    if (count == 0)
        ui_text(u, 20, 60, "empty directory", UI_TEXT_DIM, 1);

    char info[64];
    char num[12];
    int p = 0;
    const char *pre = "items ";
    while (pre[p]) { info[p] = pre[p]; p++; }
    int n = 0;
    int v = count;
    if (v == 0) num[n++] = '0';
    while (v && n < 11) { num[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n > 0) info[p++] = num[--n];
    info[p] = '\0';
    ui_text(u, 12, u->h - 28, info, UI_TEXT_DIM, 1);
    ui_text(u, u->w - 200, u->h - 28, "Up/Down select   Esc exit", UI_ACCENT, 1);
}

void _start(void)
{
    ui_t ui;
    if (!ui_open(&ui, "Files", FL_W, FL_H))
        app_exit();

    reload();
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
                if (k == SDLK_ESCAPE) {
                    app_exit();
                } else if (k == SDLK_UP) {
                    if (sel > 0) sel--;
                    dirty = 1;
                } else if (k == SDLK_DOWN) {
                    if (sel < count - 1) sel++;
                    dirty = 1;
                } else if (k == SDLK_R) {
                    reload();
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
