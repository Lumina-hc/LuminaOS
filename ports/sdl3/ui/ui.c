#include <kernel/font_ascii.h>
#include "ui.h"

#define GW 8
#define GH 16

static Uint32 map(ui_t *u, Uint32 c)
{
    (void)u;
    Uint32 r = (c >> 16) & 0xFF;
    Uint32 g = (c >> 8) & 0xFF;
    Uint32 b = c & 0xFF;
    return (r << 0) | (g << 8) | (b << 16);
}

int ui_open(ui_t *u, const char *title, int w, int h)
{
    if (!u)
        return 0;
    u->scale = 1;
    u->w = w;
    u->h = h;
    u->win = NULL;
    u->surf = NULL;
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 0;
    u->win = SDL_CreateWindow(title, w, h, 0);
    if (!u->win) {
        SDL_Quit();
        return 0;
    }
    u->surf = SDL_GetWindowSurface(u->win);
    if (!u->surf) {
        SDL_DestroyWindow(u->win);
        u->win = NULL;
        SDL_Quit();
        return 0;
    }
    u->w = u->surf->w;
    u->h = u->surf->h;
    return 1;
}

void ui_close(ui_t *u)
{
    if (!u)
        return;
    if (u->win)
        SDL_DestroyWindow(u->win);
    u->win = NULL;
    u->surf = NULL;
    SDL_Quit();
}

void ui_present(ui_t *u)
{
    if (u && u->win)
        SDL_UpdateWindowSurface(u->win);
}

void ui_fill(ui_t *u, int x, int y, int w, int h, Uint32 color)
{
    SDL_Rect r;
    if (!u || !u->surf)
        return;
    r.x = (Sint16)x;
    r.y = (Sint16)y;
    r.w = (Sint16)w;
    r.h = (Sint16)h;
    SDL_FillSurfaceRect(u->surf, &r, map(u, color));
}

void ui_border(ui_t *u, int x, int y, int w, int h, Uint32 color)
{
    if (!u || w <= 0 || h <= 0)
        return;
    ui_fill(u, x, y, w, 1, color);
    ui_fill(u, x, y + h - 1, w, 1, color);
    ui_fill(u, x, y, 1, h, color);
    ui_fill(u, x + w - 1, y, 1, h, color);
}

void ui_panel(ui_t *u, int x, int y, int w, int h, Uint32 bg, Uint32 border)
{
    if (!u)
        return;
    ui_fill(u, x, y, w, h, bg);
    ui_border(u, x, y, w, h, border);
}

void ui_text(ui_t *u, int x, int y, const char *s, Uint32 color, int scale)
{
    if (!u || !u->surf || !s || scale < 1)
        return;
    Uint32 c = map(u, color);
    Uint8 *pix = (Uint8 *)u->surf->pixels;
    int pitch = u->surf->pitch;
    const SDL_PixelFormatDetails *fd = SDL_GetPixelFormatDetails(u->surf->format);
    int bpp = fd ? fd->bytes_per_pixel : 4;
    int sw = u->surf->w;
    int sh = u->surf->h;
    int cx = x;

    for (; *s; ++s) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 0x20 || ch > 0x7F) {
            cx += GW * scale;
            continue;
        }
        const uint8_t *g = &gfx_ascii_font[(ch - 0x20) * GH];
        for (int row = 0; row < GH; ++row) {
            uint8_t bits = g[row];
            for (int col = 0; col < GW; ++col) {
                if (!(bits & (0x80 >> col)))
                    continue;
                for (int sy = 0; sy < scale; ++sy) {
                    int py = y + row * scale + sy;
                    if (py < 0 || py >= sh)
                        continue;
                    for (int sx = 0; sx < scale; ++sx) {
                        int px = cx + col * scale + sx;
                        if (px < 0 || px >= sw)
                            continue;
                        Uint8 *dst = pix + (size_t)py * pitch + (size_t)px * bpp;
                        if (bpp == 4)
                            *(Uint32 *)dst = c;
                        else if (bpp == 3) {
                            dst[0] = (Uint8)(c & 0xFF);
                            dst[1] = (Uint8)((c >> 8) & 0xFF);
                            dst[2] = (Uint8)((c >> 16) & 0xFF);
                        }
                    }
                }
            }
        }
        cx += GW * scale;
    }
}

void ui_text_half(ui_t *u, int x, int y, const char *s, Uint32 color)
{
    if (!u || !u->surf || !s)
        return;
    Uint32 c = map(u, color);
    Uint8 *pix = (Uint8 *)u->surf->pixels;
    int pitch = u->surf->pitch;
    const SDL_PixelFormatDetails *fd = SDL_GetPixelFormatDetails(u->surf->format);
    int bpp = fd ? fd->bytes_per_pixel : 4;
    int sw = u->surf->w;
    int sh = u->surf->h;
    int cx = x;

    for (; *s; ++s) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 0x20 || ch > 0x7F) {
            cx += GW;
            continue;
        }
        const uint8_t *g = &gfx_ascii_font[(ch - 0x20) * GH];
        for (int row = 0; row < GH; row += 2) {
            uint8_t bits = (uint8_t)(g[row] | g[row + 1]);
            for (int col = 0; col < GW; ++col) {
                if (!(bits & (0x80 >> col)))
                    continue;
                int py = y + row / 2;
                int px = cx + col;
                if (py < 0 || py >= sh || px < 0 || px >= sw)
                    continue;
                Uint8 *dst = pix + (size_t)py * pitch + (size_t)px * bpp;
                if (bpp == 4)
                    *(Uint32 *)dst = c;
                else if (bpp == 3) {
                    dst[0] = (Uint8)(c & 0xFF);
                    dst[1] = (Uint8)((c >> 8) & 0xFF);
                    dst[2] = (Uint8)((c >> 16) & 0xFF);
                }
            }
        }
        cx += GW;
    }
}

int ui_text_w_half(const char *s)
{
    int n = 0;
    if (!s)
        return 0;
    while (s[n])
        n++;
    return n * GW;
}

int ui_text_w(const char *s, int scale){
    int n = 0;
    if (scale < 1)
        scale = 1;
    if (!s)
        return 0;
    while (s[n])
        n++;
    return n * GW * scale;
}

int ui_text_center_x(int box_w, const char *s, int scale)
{
    int w = ui_text_w(s, scale);
    int x = (box_w - w) / 2;
    return x < 4 ? 4 : x;
}

void ui_button(ui_t *u, int x, int y, int w, int h, const char *label, int hot)
{
    if (!u)
        return;
    ui_fill(u, x, y, w, h, hot ? UI_ACCENT_HI : UI_ACCENT);
    ui_border(u, x, y, w, h, UI_BORDER);
    int ty = y + (h - GH) / 2;
    ui_text(u, x + ui_text_center_x(w, label, 1), ty, label, 0x000000, 1);
}

void ui_small_button(ui_t *u, int x, int y, int w, int h, const char *label, int primary, int hot)
{
    Uint32 bg;
    Uint32 fg;
    if (primary) {
        bg = hot ? UI_ACCENT_HI : UI_ACCENT;
        fg = 0x000000;
    } else {
        bg = hot ? 0x00303E56 : 0x00202B3E;
        fg = UI_TEXT;
    }
    ui_fill(u, x, y, w, h, bg);
    ui_border(u, x, y, w, h, UI_BORDER);
    int tw = ui_text_w_half(label);
    ui_text_half(u, x + (w - tw) / 2, y + (h - 8) / 2, label, fg);
}

void ui_field(ui_t *u, int x, int y, int w, int h, const char *text, int masked, int focused)
{
    ui_fill(u, x, y, w, h, 0x000E1622);
    ui_border(u, x, y, w, h, focused ? UI_ACCENT : UI_BORDER);

    char disp[18];
    int n = 0;
    if (text) {
        while (text[n] && n < 16) {
            disp[n] = masked ? '*' : text[n];
            n++;
        }
    }
    disp[n] = '\0';

    int ty = y + (h - 8) / 2;
    ui_text_half(u, x + 10, ty, disp, UI_TEXT);
    if (focused)
        ui_fill(u, x + 10 + n * 8, ty, 1, 8, UI_ACCENT);
}

int ui_hit(int mx, int my, int x, int y, int w, int h)
{
    return mx >= x && my >= y && mx < x + w && my < y + h;
}
