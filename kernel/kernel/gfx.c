#include <kernel/gfx.h>
#include <kernel/io.h>
#include <kernel/pmm.h>
#include <kernel/paging.h>
#include <kernel/bootinfo.h>
#include <kernel/mouse.h>
#include <kernel/font_ascii.h>

#define PCI_CONFIG_ADDR 0xCF8
#define PCI_CONFIG_DATA 0xCFC

#define FONT_BYTES_PER_CHAR 16

#define CJK_MAX_GLYPHS 256
#define CJK_GLYPH_BYTES 32

static uint32_t* lfb;
static int gfx_w;
static int gfx_h;
static int gfx_stride;
static uint8_t font[256 * FONT_BYTES_PER_CHAR];

static uint32_t cjk_cp[CJK_MAX_GLYPHS];
static uint8_t cjk_glyph[CJK_MAX_GLYPHS][CJK_GLYPH_BYTES];
static int cjk_count;

#define BACK_BUFFER_ADDR 0x00600000
#define BACK_BUFFER_SIZE 0x00A00000

#define WINDOW_SURFACE_ADDR 0x01000000
#define WINDOW_SURFACE_SIZE 0x00800000

static uint32_t* fb;
static uint32_t* back;

static uint32_t* win_surf;
static int win_surf_w;
static int win_surf_h;

static uint32_t* surf_next;
static uint32_t* surf_end;
static int win_scale = 1;

static int win_off_x;
static int win_off_y;
static int win_clip_x;
static int win_clip_y;
static int win_clip_w;
static int win_clip_h;
static int win_active;

static int cur_last_x = -1;
static int cur_last_y = -1;
static uint32_t cur_saved[16 * 16];

static uint32_t pci_read_config(uint8_t bus, uint8_t dev, uint8_t func, uint8_t reg)
{
    uint32_t addr = 0x80000000 | ((uint32_t)bus << 16) | ((uint32_t)dev << 11) | ((uint32_t)func << 8) | (reg & 0xFC);
    outl(PCI_CONFIG_ADDR, addr);
    return inl(PCI_CONFIG_DATA);
}

static uint32_t gfx_find_lfb(void)
{
    for (uint8_t dev = 0; dev < 32; dev++) {
        uint32_t id = pci_read_config(0, dev, 0, 0x00);
        if ((id & 0xFFFF) == 0xFFFF) continue;
        uint32_t cls = pci_read_config(0, dev, 0, 0x08);
        if (((cls >> 24) & 0xFF) == 0x03)
            return pci_read_config(0, dev, 0, 0x10) & 0xFFFFFFF0;
    }
    return 0;
}

static int font_glyph_ok(const uint8_t* f, char c)
{
    const uint8_t* g = f + (uint8_t)c * FONT_BYTES_PER_CHAR;
    if (c == 'A') {
        if (g[0] != 0x00 || g[1] != 0x00 || g[15] != 0x00) return 0;
        int fe = 0;
        int c6 = 0;
        for (int i = 2; i < 15; i++) {
            if (g[i] == 0xFE) fe++;
            if (g[i] == 0xC6) c6++;
        }
        if (fe != 1) return 0;
        if (c6 < 3) return 0;
        return 1;
    }
    return 1;
}

static void font_read_cfg(int mapv, int plane, int seqmode, uint8_t* out)
{
    uint8_t save_gc4 = inb(0x3CE);
    outb(0x3CE, 0x04); uint8_t save_gc5 = inb(0x3CF);
    outb(0x3CE, 0x05); uint8_t save_gc6 = inb(0x3CF);
    outb(0x3CE, 0x06); uint8_t save_gc7 = inb(0x3CF);
    uint8_t save_sr4 = inb(0x3C4);
    outb(0x3C4, 0x04); uint8_t save_sr5 = inb(0x3C5);

    outb(0x3C4, 0x04); outb(0x3C5, seqmode);
    outb(0x3CE, 0x04); outb(0x3CF, plane);
    outb(0x3CE, 0x05); outb(0x3CF, 0x00);
    outb(0x3CE, 0x06); outb(0x3CF, mapv);

    for (int c = 0; c < 256; c++)
        for (int row = 0; row < FONT_BYTES_PER_CHAR; row++)
            out[c * FONT_BYTES_PER_CHAR + row] = *(const uint8_t*)(uintptr_t)(0xA0000 + c * 32 + row);

    outb(0x3C4, 0x04); outb(0x3C5, save_sr5);
    outb(0x3C4, save_sr4);
    outb(0x3CE, 0x04); outb(0x3CF, save_gc5);
    outb(0x3CE, 0x05); outb(0x3CF, save_gc6);
    outb(0x3CE, 0x06); outb(0x3CF, save_gc7);
    outb(0x3CE, save_gc4);
}

static void font_init(void)
{
    static const int planes[4] = {2, 3, 0, 1};
    static const int seqs[2] = {0x02, 0x00};
    for (int s = 0; s < 2; s++) {
        for (int i = 0; i < 4; i++) {
            font_read_cfg(0x00, planes[i], seqs[s], font);
            if (font_glyph_ok(font, 'A'))
                return;
        }
    }
    for (int c = 0x20; c <= 0x7F; c++)
        for (int i = 0; i < FONT_BYTES_PER_CHAR; i++)
            font[c * FONT_BYTES_PER_CHAR + i] = gfx_ascii_font[(c - 0x20) * FONT_BYTES_PER_CHAR + i];
}

void gfx_init(uint16_t width, uint16_t height)
{
    font_init();

    uint64_t base = 0;
    uint64_t fbsize = 0;
    lum_boot_info_t* bi = lum_boot_info();

    if (bi->Magic == LUMINA_BOOT_MAGIC && bi->FrameBufferBase) {
        base = bi->FrameBufferBase;
        gfx_w = (int)bi->Width;
        gfx_h = (int)bi->Height;
        gfx_stride = bi->Stride ? (int)bi->Stride : gfx_w;
        fbsize = bi->FrameBufferSize ? bi->FrameBufferSize
                                     : (uint64_t)gfx_h * gfx_stride * 4;
        debug_puts("[gfx] uefi fb base=");
        debug_puts("\n");
    } else {
        base = gfx_find_lfb();
        gfx_w = width;
        gfx_h = height;
        gfx_stride = width;
        fbsize = (uint64_t)height * width * 4;
    }

    if (base)
        paging_map_region(base, fbsize + PAGE_SIZE_2M);

    lfb = (uint32_t*)(uintptr_t)base;

    if (!back)
        pmm_reserve(BACK_BUFFER_ADDR, BACK_BUFFER_SIZE);
    back = (uint32_t*)BACK_BUFFER_ADDR;
    fb = lfb;

    if (!surf_next) {
        pmm_reserve(WINDOW_SURFACE_ADDR, WINDOW_SURFACE_SIZE);
        surf_next = (uint32_t*)WINDOW_SURFACE_ADDR;
        surf_end = (uint32_t*)(WINDOW_SURFACE_ADDR + WINDOW_SURFACE_SIZE);
    }

    mouse_set_bounds(gfx_w, gfx_h);
}

uint32_t* gfx_surface_alloc(int w, int h)
{
    if (w <= 0 || h <= 0) return 0;
    uintptr_t bytes = (uintptr_t)w * (uintptr_t)h * 4;
    bytes = (bytes + 15) & ~(uintptr_t)15;
    uintptr_t used = (uintptr_t)(surf_next - (uint32_t*)WINDOW_SURFACE_ADDR);
    if (used + bytes > WINDOW_SURFACE_SIZE) return 0;
    uint32_t* p = surf_next;
    surf_next = (uint32_t*)((uintptr_t)surf_next + bytes);
    for (uintptr_t i = 0; i < bytes / 4; i++)
        p[i] = 0;
    return p;
}

void gfx_set_window_surface(uint32_t* buf, int w, int h)
{
    win_surf = buf;
    win_surf_w = w;
    win_surf_h = h;
}

void gfx_blit_to_back(const uint32_t* src, int sw, int sh, int dx, int dy,
                      int cx, int cy, int cw, int ch)
{
    gfx_blit_to_back_stride(src, sw, sw, sh, dx, dy, cx, cy, cw, ch);
}

void gfx_blit_to_back_stride(const uint32_t* src, int stride, int sw, int sh,
                             int dx, int dy, int cx, int cy, int cw, int ch)
{
    if (!src || !back) return;
    if (stride <= 0) stride = sw;
    if (cx < 0) { cw += cx; cx = 0; }
    if (cy < 0) { ch += cy; cy = 0; }
    if (cx + cw > gfx_w) cw = gfx_w - cx;
    if (cy + ch > gfx_h) ch = gfx_h - cy;
    if (cw <= 0 || ch <= 0) return;

    int x0 = dx > cx ? dx : cx;
    int y0 = dy > cy ? dy : cy;
    int x1 = dx + sw; if (x1 > cx + cw) x1 = cx + cw;
    int y1 = dy + sh; if (y1 > cy + ch) y1 = cy + ch;
    if (x1 <= x0 || y1 <= y0) return;

    for (int y = y0; y < y1; y++) {
        const uint32_t* s = src + (y - dy) * stride + (x0 - dx);
        uint32_t* d = back + y * gfx_stride + x0;
        for (int x = 0; x < x1 - x0; x++)
            d[x] = s[x];
    }
}

void gfx_blit_to_back_scaled(const uint32_t* src, int stride, int sw, int sh,
                             int scale, int cx, int cy, int cw, int ch)
{
    if (!src || !back || scale < 1) return;
    if (stride <= 0) stride = sw;
    if (cx < 0) { cw += cx; cx = 0; }
    if (cy < 0) { ch += cy; cy = 0; }
    if (cx + cw > gfx_w) cw = gfx_w - cx;
    if (cy + ch > gfx_h) ch = gfx_h - cy;
    if (cw <= 0 || ch <= 0) return;

    for (int y = cy; y < cy + ch; y++) {
        int sy = y / scale;
        if (sy >= sh) break;
        const uint32_t* s = src + sy * stride;
        uint32_t* d = back + y * gfx_stride;
        int sxmax = cw / scale + 1;
        for (int x = cx; x < cx + cw; x++) {
            int sx = x / scale;
            if (sx >= sw) break;
            d[x] = s[sx];
        }
        (void)sxmax;
    }
}

void gfx_begin(void)
{
    fb = (win_active && win_surf) ? win_surf : back;
}
static void gfx_cursor_erase(void)
{
    if (cur_last_x < 0) return;
    for (int r = 0; r < 16; r++)
        for (int c = 0; c < 16; c++) {
            int px = cur_last_x + c;
            int py = cur_last_y + r;
            if (px >= 0 && py >= 0 && px < gfx_w && py < gfx_h)
                lfb[py * gfx_stride + px] = cur_saved[r * 16 + c];
        }
    cur_last_x = -1;
    cur_last_y = -1;
}

void gfx_flush_rect(int x, int y, int w, int h)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > gfx_w) w = gfx_w - x;
    if (y + h > gfx_h) h = gfx_h - y;
    if (w <= 0 || h <= 0) return;

    gfx_cursor_erase();
    for (int yy = y; yy < y + h; yy++) {
        uint32_t* src = back + yy * gfx_stride + x;
        uint32_t* dst = lfb + yy * gfx_stride + x;
        for (int xx = 0; xx < w; xx++)
            dst[xx] = src[xx];
    }
    fb = lfb;
    gfx_cursor_show(mouse_x(), mouse_y());
}

void gfx_flush(void)
{
    if (win_active && win_surf) {
        if (win_scale > 1) {
            gfx_blit_to_back_scaled(win_surf, 0, win_surf_w, win_surf_h,
                                    win_scale, 0, 0, gfx_w, gfx_h);
            gfx_flush_rect(0, 0, gfx_w, gfx_h);
            return;
        }
        gfx_blit_to_back(win_surf, win_surf_w, win_surf_h, win_clip_x, win_clip_y, 0, 0, gfx_w, gfx_h);
        gfx_flush_rect(win_clip_x, win_clip_y, win_clip_w, win_clip_h);
        return;
    }
    if (win_active)
        gfx_flush_rect(win_clip_x, win_clip_y, win_clip_w, win_clip_h);
    else
        gfx_flush_rect(0, 0, gfx_w, gfx_h);
    fb = lfb;
}

static void vga_text_mode_restore(void)
{
    outb(0x3C2, 0x67);

    static const uint8_t seq[5] = {0x03, 0x08, 0x03, 0x00, 0x03};
    for (int i = 0; i < 5; i++) {
        outb(0x3C4, i);
        outb(0x3C5, seq[i]);
    }

    outb(0x3D4, 0x11); outb(0x3D5, 0x0E);
    static const uint8_t crtc[25] = {
        0x5F, 0x4F, 0x50, 0x82, 0x55, 0x81, 0xBF, 0x1F,
        0x00, 0x4F, 0x0D, 0x0E, 0x00, 0x00, 0x00, 0x00,
        0x9C, 0x8E, 0x8F, 0x28, 0x1F, 0x96, 0xB9, 0xA3, 0xFF
    };
    for (int i = 0; i < 25; i++) {
        outb(0x3D4, i);
        outb(0x3D5, crtc[i]);
    }

    static const uint8_t gc[9] = {0x00, 0x00, 0x00, 0x00, 0x03, 0x00, 0x05, 0x0F, 0xFF};
    for (int i = 0; i < 9; i++) {
        outb(0x3CE, i);
        outb(0x3CF, gc[i]);
    }

    inb(0x3DA);
    static const uint8_t attr[16] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14, 0x07,
        0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F
    };
    for (int i = 0; i < 16; i++) {
        outb(0x3C0, i);
        outb(0x3C0, attr[i]);
    }
    outb(0x3C0, 0x10); outb(0x3C0, 0x0C);
    outb(0x3C0, 0x11); outb(0x3C0, 0x00);
    outb(0x3C0, 0x12); outb(0x3C0, 0x0F);
    outb(0x3C0, 0x13); outb(0x3C0, 0x08);
    outb(0x3C0, 0x14); outb(0x3C0, 0x00);
    outb(0x3C0, 0x20);

    static const uint8_t dac[16][3] = {
        {0, 0, 0}, {0, 0, 170}, {0, 170, 0}, {0, 170, 170},
        {170, 0, 0}, {170, 0, 170}, {170, 85, 0}, {170, 170, 170},
        {85, 85, 85}, {85, 85, 255}, {85, 255, 85}, {85, 255, 255},
        {255, 85, 85}, {255, 85, 255}, {255, 255, 85}, {255, 255, 255}
    };
    outb(0x3C8, 0);
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 3; j++)
            outb(0x3C9, dac[i][j]);
}

void gfx_disable(void)
{
    vga_text_mode_restore();
    lfb = 0;
    gfx_w = 0;
    gfx_h = 0;
}

int gfx_width(void)
{
    return gfx_w;
}

int gfx_height(void)
{
    return gfx_h;
}

void gfx_set_window_scale(int scale)
{
    win_scale = scale >= 1 ? scale : 1;
}

void gfx_set_window(int x, int y, int w, int h)
{
    win_scale = 1;
    win_off_x = x;
    win_off_y = y;
    win_clip_x = x;
    win_clip_y = y;
    win_clip_w = w;
    win_clip_h = h;
    win_active = 1;
}

void gfx_clear_window(void)
{
    win_active = 0;
    win_surf = 0;
    win_surf_w = 0;
    win_surf_h = 0;
}

int gfx_window_w(void)
{
    return win_active ? win_clip_w : gfx_w;
}

int gfx_window_h(void)
{
    return win_active ? win_clip_h : gfx_h;
}

void gfx_clear(uint32_t color)
{
    if (win_active) {
        if (win_surf) {
            gfx_fill_rect(0, 0, win_surf_w, win_surf_h, color);
            return;
        }
        gfx_fill_rect(0, 0, win_clip_w, win_clip_h, color);
        return;
    }
    for (int y = 0; y < gfx_h; y++)
        for (int x = 0; x < gfx_w; x++)
            fb[y * gfx_stride + x] = color;
}

void gfx_putpixel(int x, int y, uint32_t color)
{
    if (win_active) {
        if (win_surf) {
            if (x < 0 || y < 0 || x >= win_surf_w || y >= win_surf_h) return;
            fb[y * win_surf_w + x] = color;
            return;
        }
        x += win_off_x;
        y += win_off_y;
        if (x < win_clip_x || y < win_clip_y) return;
        if (x >= win_clip_x + win_clip_w || y >= win_clip_y + win_clip_h) return;
    }
    if (x < 0 || y < 0 || x >= gfx_w || y >= gfx_h) return;
    fb[y * gfx_stride + x] = color;
}

void gfx_fill_rect(int x, int y, int w, int h, uint32_t color)
{
    if (win_active) {
        if (win_surf) {
            int sw = win_surf_w, sh = win_surf_h;
            if (x < 0) { w += x; x = 0; }
            if (y < 0) { h += y; y = 0; }
            if (x >= sw || y >= sh) return;
            if (x + w > sw) w = sw - x;
            if (y + h > sh) h = sh - y;
            if (w <= 0 || h <= 0) return;
            for (int yy = 0; yy < h; yy++) {
                uint32_t* d = fb + (y + yy) * sw + x;
                for (int xx = 0; xx < w; xx++)
                    d[xx] = color;
            }
            return;
        }
        x += win_off_x;
        y += win_off_y;
        int wx0 = win_clip_x;
        int wy0 = win_clip_y;
        int wx1 = win_clip_x + win_clip_w;
        int wy1 = win_clip_y + win_clip_h;
        if (x < wx0) { w -= wx0 - x; x = wx0; }
        if (y < wy0) { h -= wy0 - y; y = wy0; }
        if (x + w > wx1) w = wx1 - x;
        if (y + h > wy1) h = wy1 - y;
        if (w <= 0 || h <= 0) return;
    }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x >= gfx_w || y >= gfx_h) return;
    if (w > gfx_w - x) w = gfx_w - x;
    if (h > gfx_h - y) h = gfx_h - y;
    for (int yy = 0; yy < h; yy++) {
        uint32_t* row = fb + (y + yy) * gfx_stride + x;
        for (int xx = 0; xx < w; xx++)
            row[xx] = color;
    }
}

void gfx_draw_rect(int x, int y, int w, int h, uint32_t color)
{
    gfx_fill_rect(x, y, w, 1, color);
    gfx_fill_rect(x, y + h - 1, w, 1, color);
    gfx_fill_rect(x, y, 1, h, color);
    gfx_fill_rect(x + w - 1, y, 1, h, color);
}

void gfx_draw_char(int x, int y, char c, uint32_t fg, uint32_t bg)
{
    const uint8_t* g = font + (uint8_t)c * FONT_BYTES_PER_CHAR;
    int transparent = (bg == GFX_TRANSPARENT);
    for (int row = 0; row < FONT_BYTES_PER_CHAR; row++) {
        uint8_t bits = g[row];
        for (int col = 0; col < 8; col++) {
            if ((bits >> (7 - col)) & 1) {
                gfx_putpixel(x + col, y + row, fg);
            } else if (!transparent) {
                gfx_putpixel(x + col, y + row, bg);
            }
        }
    }
}

static int cjk_find(uint32_t cp)
{
    for (int i = 0; i < cjk_count; i++)
        if (cjk_cp[i] == cp)
            return i;
    return -1;
}

static void gfx_draw_cjk_glyph(int x, int y, int idx, uint32_t fg, uint32_t bg)
{
    const uint8_t* g = cjk_glyph[idx];
    int transparent = (bg == GFX_TRANSPARENT);
    for (int row = 0; row < 16; row++) {
        uint16_t bits = (uint16_t)g[row * 2] | ((uint16_t)g[row * 2 + 1] << 8);
        for (int col = 0; col < 16; col++) {
            if ((bits >> (15 - col)) & 1) {
                gfx_putpixel(x + col, y + row, fg);
            } else if (!transparent) {
                gfx_putpixel(x + col, y + row, bg);
            }
        }
    }
}

static int utf8_decode(const char** pp)
{
    const uint8_t* s = (const uint8_t*)*pp;
    uint8_t b0 = s[0];
    if (b0 < 0x80) {
        *pp += 1;
        return b0;
    }
    if ((b0 & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
        *pp += 2;
        return ((b0 & 0x1F) << 6) | (s[1] & 0x3F);
    }
    if ((b0 & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *pp += 3;
        return ((b0 & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    }
    if ((b0 & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
        *pp += 4;
        return ((b0 & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
    }
    *pp += 1;
    return b0;
}

void gfx_draw_text(int x, int y, const char* s, uint32_t fg, uint32_t bg)
{
    int cx = x;
    while (*s) {
        const char* cur = s;
        int cp = utf8_decode(&cur);
        if (cp == '\n') {
            cx = x;
            y += FONT_BYTES_PER_CHAR;
            s = cur;
            continue;
        }
        if (cp < 0x80) {
            gfx_draw_char(cx, y, (char)cp, fg, bg);
            cx += 8;
        } else {
            int idx = cjk_find(cp);
            if (idx >= 0) {
                gfx_draw_cjk_glyph(cx, y, idx, fg, bg);
                cx += 16;
            } else {
                gfx_draw_char(cx, y, '?', fg, bg);
                cx += 8;
            }
        }
        s = cur;
    }
}

int gfx_text_width(const char* s)
{
    int w = 0;
    while (*s) {
        const char* cur = s;
        int cp = utf8_decode(&cur);
        if (cp == '\n') {
            s = cur;
            continue;
        }
        if (cp < 0x80) w += 8;
        else w += 16;
        s = cur;
    }
    return w;
}

void gfx_cjk_load(const void* data, uint32_t size)
{
    const uint8_t* p = (const uint8_t*)data;
    cjk_count = 0;
    if (size < 6) return;
    if (p[0] != 'L' || p[1] != 'Z' || p[2] != 'F' || p[3] != '1') return;
    int count = p[4] | (p[5] << 8);
    uint32_t off = 6;
    for (int i = 0; i < count && i < CJK_MAX_GLYPHS; i++) {
        if (off + 36 > size) break;
        uint32_t cp = (uint32_t)p[off] | ((uint32_t)p[off + 1] << 8) |
                      ((uint32_t)p[off + 2] << 16) | ((uint32_t)p[off + 3] << 24);
        off += 4;
        for (int b = 0; b < CJK_GLYPH_BYTES; b++)
            cjk_glyph[i][b] = p[off + b];
        cjk_cp[i] = cp;
        cjk_count++;
        off += CJK_GLYPH_BYTES;
    }
}

int gfx_cjk_count(void)
{
    return cjk_count;
}

static const uint16_t gfx_cursor_arrow[16] = {
    0x0001, 0x0003, 0x0007, 0x000F,
    0x001F, 0x003F, 0x007F, 0x00FF,
    0x01FF, 0x03FF, 0x07FF, 0x0E07,
    0x1C07, 0x3807, 0x7007, 0xE007,
};

void gfx_cursor_reset(void)
{
    cur_last_x = -1;
    cur_last_y = -1;
}

void gfx_draw_cursor_abs(int x, int y)
{
    if (cur_last_x >= 0) {
        for (int r = 0; r < 16; r++)
            for (int c = 0; c < 16; c++) {
                int px = cur_last_x + c;
                int py = cur_last_y + r;
                if (px >= 0 && py >= 0 && px < gfx_w && py < gfx_h)
                    fb[py * gfx_stride + px] = cur_saved[r * 16 + c];
            }
    }

    for (int r = 0; r < 16; r++)
        for (int c = 0; c < 16; c++) {
            int px = x + c;
            int py = y + r;
            if (px >= 0 && py >= 0 && px < gfx_w && py < gfx_h)
                cur_saved[r * 16 + c] = fb[py * gfx_stride + px];
        }

    for (int r = 0; r < 16; r++) {
        uint16_t bits = gfx_cursor_arrow[r];
        for (int c = 0; c < 16; c++) {
            if (bits & (1 << c)) {
                int px = x + c;
                int py = y + r;
                if (px >= 0 && py >= 0 && px < gfx_w && py < gfx_h)
                    fb[py * gfx_stride + px] = 0xFFFFFF;
            }
        }
    }

    cur_last_x = x;
    cur_last_y = y;
}

void gfx_cursor_show(int x, int y)
{
    fb = lfb;
    gfx_draw_cursor_abs(x, y);
}
