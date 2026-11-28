#ifndef LUMINA_SDL_UI_H
#define LUMINA_SDL_UI_H

#include <SDL3/SDL.h>

#define UI_W 480
#define UI_H 320

#define UI_BG        0x001E1E1E
#define UI_PANEL     0x00282828
#define UI_PANEL_HI  0x00323232
#define UI_BORDER    0x00404040
#define UI_ACCENT    0x00FF7A45
#define UI_ACCENT_HI 0x00FF9866
#define UI_TEXT      0x00E8E8E8
#define UI_TEXT_DIM  0x00909090

typedef struct {
    SDL_Window *win;
    SDL_Surface *surf;
    int w;
    int h;
    int scale;
} ui_t;

int ui_open(ui_t *u, const char *title, int w, int h);
void ui_close(ui_t *u);
void ui_present(ui_t *u);
void ui_fill(ui_t *u, int x, int y, int w, int h, Uint32 color);
void ui_border(ui_t *u, int x, int y, int w, int h, Uint32 color);
void ui_panel(ui_t *u, int x, int y, int w, int h, Uint32 bg, Uint32 border);
void ui_text(ui_t *u, int x, int y, const char *s, Uint32 color, int scale);
void ui_text_half(ui_t *u, int x, int y, const char *s, Uint32 color);
int ui_text_w(const char *s, int scale);
int ui_text_w_half(const char *s);
int ui_text_center_x(int box_w, const char *s, int scale);
void ui_button(ui_t *u, int x, int y, int w, int h, const char *label, int hot);
void ui_small_button(ui_t *u, int x, int y, int w, int h, const char *label, int primary, int hot);
void ui_field(ui_t *u, int x, int y, int w, int h, const char *text, int masked, int focused);
int ui_hit(int mx, int my, int x, int y, int w, int h);

#endif
