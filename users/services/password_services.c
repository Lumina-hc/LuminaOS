#include <users/password_services.h>
#include <users/render.h>
#include <kernel/gfx.h>

#define PS_PANEL_W 480
#define PS_PANEL_H 336
#define PS_PAD_X   44
#define PS_BOX_W   392
#define PS_BOX_H   36
#define PS_BTN_W   150
#define PS_BTN_H   34
#define PS_GUEST_W 176

#define PS_COL_PANEL  0x00101823
#define PS_COL_BORDER 0x002A3547
#define PS_COL_TITLE  0x00FFFFFF
#define PS_COL_LABEL  0x00A8B3C4
#define PS_COL_ACCENT 0x004C8DFF
#define PS_COL_DIM    0x0090A0B6
#define PS_COL_TEXT   0x00FFFFFF
#define PS_COL_BTN2   0x00202B3E

static gfx_input_t ps_name;
static gfx_input_t ps_pass;

static int ps_px;
static int ps_py;
static int ps_ready;
static int ps_action;

static void ps_layout(void)
{
    int w = gfx_width();
    int h = gfx_height();
    ps_px = (w - PS_PANEL_W) / 2;
    ps_py = (h - PS_PANEL_H) / 2;
    if (ps_px < 0)
        ps_px = 0;
    if (ps_py < 0)
        ps_py = 0;
}

static int ps_box_x(void)
{
    return ps_px + PS_PAD_X;
}

static int ps_login_x(void)
{
    return ps_px + PS_PANEL_W - PS_PAD_X - PS_BTN_W;
}

static int ps_hit_rect(int bx, int by, int bw, int bh, int mx, int my)
{
    return mx >= bx && mx < bx + bw && my >= by && my < by + bh;
}

static void ps_focus(gfx_input_t* target)
{
    input_set_focus(&ps_name, &ps_name == target);
    input_set_focus(&ps_pass, &ps_pass == target);
}

static void ps_label(int y, const char* text)
{
    gfx_draw_text(ps_box_x(), ps_py + y, text, PS_COL_LABEL, GFX_TRANSPARENT);
}

static void ps_button(int x, int y, int w, const char* text, int primary)
{
    int bx = x;
    int by = ps_py + y;
    int tw = gfx_text_width(text);
    gfx_fill_rect(bx, by, w, PS_BTN_H, primary ? PS_COL_ACCENT : PS_COL_BTN2);
    if (!primary)
        gfx_draw_rect(bx, by, w, PS_BTN_H, PS_COL_BORDER);
    gfx_draw_text(bx + (w - tw) / 2, by + (PS_BTN_H - 8) / 2, text,
                  PS_COL_TEXT, GFX_TRANSPARENT);
}

void name_input_init(void)
{
    if (!ps_ready) {
        ps_layout();
        ps_ready = 1;
    }
    input_init(&ps_name, ps_box_x(), ps_py + 108, PS_BOX_W, PS_BOX_H, 16);
}

void password_input_init(void)
{
    if (!ps_ready) {
        ps_layout();
        ps_ready = 1;
    }
    input_init(&ps_pass, ps_box_x(), ps_py + 182, PS_BOX_W, PS_BOX_H, 16);
    ps_pass.masked = 1;
}

void password_service_init(void)
{
    ps_layout();
    ps_ready = 1;
    ps_action = 0;
    name_input_init();
    password_input_init();
    ps_focus(&ps_name);
}

void password_service_draw(void)
{
    if (!ps_ready)
        password_service_init();

    gfx_fill_rect(ps_px, ps_py, PS_PANEL_W, PS_PANEL_H, PS_COL_PANEL);
    gfx_draw_rect(ps_px, ps_py, PS_PANEL_W, PS_PANEL_H, PS_COL_BORDER);
    gfx_fill_rect(ps_px, ps_py, PS_PANEL_W, 3, PS_COL_ACCENT);

    const char* title = "LuminaOS";
    gfx_draw_text(ps_px + (PS_PANEL_W - gfx_text_width(title)) / 2, ps_py + 22,
                  title, PS_COL_TITLE, GFX_TRANSPARENT);

    const char* sub = "Sign in to continue";
    gfx_draw_text(ps_px + (PS_PANEL_W - gfx_text_width(sub)) / 2, ps_py + 44,
                  sub, PS_COL_DIM, GFX_TRANSPARENT);

    ps_label(86, "User");
    ps_label(160, "Password");

    ps_button(ps_box_x(), 250, PS_GUEST_W, "Continue as guest", 0);
    ps_button(ps_login_x(), 250, PS_BTN_W, "Login", 1);

    const char* hint = "Tab: switch field    Enter: submit    Esc: guest shell";
    gfx_draw_text(ps_px + (PS_PANEL_W - gfx_text_width(hint)) / 2, ps_py + 302,
                  hint, PS_COL_DIM, GFX_TRANSPARENT);

    input_draw(&ps_name);
    input_draw(&ps_pass);
}

void password_service_key(int key)
{
    if (!ps_ready)
        password_service_init();

    if (key == '\t') {
        if (ps_name.focused)
            ps_focus(&ps_pass);
        else
            ps_focus(&ps_name);
        return;
    }
    if (key == '\n') {
        ps_action = 1;
        return;
    }

    if (ps_name.focused)
        input_on_key(&ps_name, key);
    else if (ps_pass.focused)
        input_on_key(&ps_pass, key);
}

void password_service_mouse(int mx, int my, int click)
{
    if (!ps_ready)
        password_service_init();
    if (!click)
        return;

    if (ps_hit_rect(ps_login_x(), ps_py + 250, PS_BTN_W, PS_BTN_H, mx, my)) {
        ps_action = 1;
        return;
    }
    if (ps_hit_rect(ps_box_x(), ps_py + 250, PS_GUEST_W, PS_BTN_H, mx, my)) {
        ps_action = 3;
        return;
    }

    if (input_hit(&ps_name, mx, my))
        ps_focus(&ps_name);
    else if (input_hit(&ps_pass, mx, my))
        ps_focus(&ps_pass);
}

void password_service_tick(uint32_t now_ms)
{
    if (!ps_ready)
        return;
    input_tick(&ps_name, now_ms);
    input_tick(&ps_pass, now_ms);
}

int password_service_action(void)
{
    return ps_action;
}

void password_service_reset_action(void)
{
    ps_action = 0;
}

void password_service_clear(void)
{
    if (!ps_ready) {
        password_service_init();
        return;
    }
    input_clear(&ps_name);
    input_clear(&ps_pass);
    ps_action = 0;
    ps_focus(&ps_name);
}

const char* name_input_value(void)
{
    return ps_name.text;
}

const char* password_input_value(void)
{
    return ps_pass.text;
}
