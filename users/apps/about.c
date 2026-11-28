#define SDL_MAIN_HANDLED 1
#include <SDL3/SDL.h>
#include "ui.h"

static void lumina_exit(void)
{
    __asm__ volatile ("int $0x80" : : "a"(0L), "D"(0L), "S"(0L), "d"(0L), "c"(0L));
    for (;;) { }
}

static void row(ui_t *u, int y, const char *label, const char *value)
{
    ui_text(u, 40, y, label, UI_TEXT_DIM, 1);
    ui_text(u, 200, y, value, UI_TEXT, 1);
}

static void render(ui_t *u)
{
    ui_fill(u, 0, 0, u->w, u->h, UI_BG);

    ui_fill(u, 0, 0, u->w, 56, UI_ACCENT);
    ui_text(u, 24, 14, "LuminaOS", 0x00181818, 2);
    ui_text(u, 24 + ui_text_w("LuminaOS", 2) + 12, 22, "v0.7.6", 0x00402010, 1);

    ui_text(u, 40, 82, "A small hobby operating system", UI_TEXT, 1);
    ui_text(u, 40, 102, "built for learning and fun.", UI_TEXT, 1);

    row(u, 140, "Architecture", "x86_64 (64-bit)");
    row(u, 162, "Kernel", "Hybrid");
    row(u, 184, "Filesystem", "FAT16");
    row(u, 206, "GUI", "Lumina Desktop");
    row(u, 228, "Compositor", "Wayland over SDL3");

    ui_text(u, 40, u->h - 30, "Esc or the X button closes this window", UI_TEXT_DIM, 1);
}

void _start(void)
{
    ui_t ui;
    if (!ui_open(&ui, "About", 480, 320))
        lumina_exit();

    render(&ui);
    ui_present(&ui);

    for (;;) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT)
                lumina_exit();
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)
                lumina_exit();
        }
        SDL_Delay(10);
    }
}
