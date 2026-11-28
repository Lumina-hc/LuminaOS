/*
 * Minimal xkbcommon for the LuminaOS Wayland client.
 *
 * There is no XKB keymap compiler here: a built-in US layout table maps evdev
 * keycodes to keysyms, and modifier masks are fixed bit assignments.  This is
 * enough for the SDL3 Wayland driver, which only needs keysyms, levels and
 * UTF-8 text out of the keyboard path.
 */

#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <stdint.h>
#include <stddef.h>

struct xkb_context {
    int used;
};

struct xkb_keymap {
    int used;
};

struct xkb_state {
    xkb_mod_mask_t depressed;
    xkb_mod_mask_t latched;
    xkb_mod_mask_t locked;
};

struct xkb_compose_table {
    int used;
};

struct xkb_compose_state {
    int used;
};

static uint8_t xkb_arena[16 * 1024];
static size_t xkb_used;

static void *xkb_alloc(size_t n)
{
    n = (n + 7) & ~(size_t)7;
    if (xkb_used + n > sizeof(xkb_arena))
        return NULL;
    void *p = xkb_arena + xkb_used;
    xkb_used += n;
    uint8_t *d = (uint8_t *)p;
    for (size_t i = 0; i < n; i++)
        d[i] = 0;
    return p;
}

#define MOD_SHIFT (1u << 0)
#define MOD_CAPS (1u << 1)
#define MOD_CTRL (1u << 2)
#define MOD_ALT (1u << 3)
#define MOD_NUM (1u << 4)
#define MOD_MOD3 (1u << 5)
#define MOD_LOGO (1u << 6)
#define MOD_MOD5 (1u << 7)

static int str_eq(const char *a, const char *b)
{
    if (!a || !b)
        return 0;
    while (*a && *b && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

struct key_row {
    uint32_t keycode;
    uint32_t sym;
    uint32_t shift_sym;
};

static const struct key_row key_rows[] = {
    { 9, XKB_KEY_Escape, XKB_KEY_Escape },
    { 10, XKB_KEY_1, XKB_KEY_exclam },
    { 11, XKB_KEY_2, XKB_KEY_at },
    { 12, XKB_KEY_3, XKB_KEY_numbersign },
    { 13, XKB_KEY_4, XKB_KEY_dollar },
    { 14, XKB_KEY_5, XKB_KEY_percent },
    { 15, XKB_KEY_6, XKB_KEY_asciicircum },
    { 16, XKB_KEY_7, XKB_KEY_ampersand },
    { 17, XKB_KEY_8, XKB_KEY_asterisk },
    { 18, XKB_KEY_9, XKB_KEY_parenleft },
    { 19, XKB_KEY_0, XKB_KEY_parenright },
    { 20, XKB_KEY_minus, XKB_KEY_underscore },
    { 21, XKB_KEY_equal, XKB_KEY_plus },
    { 22, XKB_KEY_BackSpace, XKB_KEY_BackSpace },
    { 23, XKB_KEY_Tab, XKB_KEY_Tab },
    { 24, XKB_KEY_q, XKB_KEY_Q },
    { 25, XKB_KEY_w, XKB_KEY_W },
    { 26, XKB_KEY_e, XKB_KEY_E },
    { 27, XKB_KEY_r, XKB_KEY_R },
    { 28, XKB_KEY_t, XKB_KEY_T },
    { 29, XKB_KEY_y, XKB_KEY_Y },
    { 30, XKB_KEY_u, XKB_KEY_U },
    { 31, XKB_KEY_i, XKB_KEY_I },
    { 32, XKB_KEY_o, XKB_KEY_O },
    { 33, XKB_KEY_p, XKB_KEY_P },
    { 34, XKB_KEY_bracketleft, XKB_KEY_braceleft },
    { 35, XKB_KEY_bracketright, XKB_KEY_braceright },
    { 36, XKB_KEY_Return, XKB_KEY_Return },
    { 37, XKB_KEY_Control_L, XKB_KEY_Control_L },
    { 38, XKB_KEY_a, XKB_KEY_A },
    { 39, XKB_KEY_s, XKB_KEY_S },
    { 40, XKB_KEY_d, XKB_KEY_D },
    { 41, XKB_KEY_f, XKB_KEY_F },
    { 42, XKB_KEY_g, XKB_KEY_G },
    { 43, XKB_KEY_h, XKB_KEY_H },
    { 44, XKB_KEY_j, XKB_KEY_J },
    { 45, XKB_KEY_k, XKB_KEY_K },
    { 46, XKB_KEY_l, XKB_KEY_L },
    { 47, XKB_KEY_semicolon, XKB_KEY_colon },
    { 48, XKB_KEY_apostrophe, XKB_KEY_quotedbl },
    { 49, XKB_KEY_grave, XKB_KEY_asciitilde },
    { 50, XKB_KEY_Shift_L, XKB_KEY_Shift_L },
    { 51, XKB_KEY_backslash, XKB_KEY_bar },
    { 52, XKB_KEY_z, XKB_KEY_Z },
    { 53, XKB_KEY_x, XKB_KEY_X },
    { 54, XKB_KEY_c, XKB_KEY_C },
    { 55, XKB_KEY_v, XKB_KEY_V },
    { 56, XKB_KEY_b, XKB_KEY_B },
    { 57, XKB_KEY_n, XKB_KEY_N },
    { 58, XKB_KEY_m, XKB_KEY_M },
    { 59, XKB_KEY_comma, XKB_KEY_less },
    { 60, XKB_KEY_period, XKB_KEY_greater },
    { 61, XKB_KEY_slash, XKB_KEY_question },
    { 62, XKB_KEY_Shift_R, XKB_KEY_Shift_R },
    { 63, XKB_KEY_KP_Multiply, XKB_KEY_KP_Multiply },
    { 64, XKB_KEY_Alt_L, XKB_KEY_Alt_L },
    { 65, XKB_KEY_space, XKB_KEY_space },
    { 66, XKB_KEY_Caps_Lock, XKB_KEY_Caps_Lock },
    { 67, XKB_KEY_F1, XKB_KEY_F1 },
    { 68, XKB_KEY_F2, XKB_KEY_F2 },
    { 69, XKB_KEY_F3, XKB_KEY_F3 },
    { 70, XKB_KEY_F4, XKB_KEY_F4 },
    { 71, XKB_KEY_F5, XKB_KEY_F5 },
    { 72, XKB_KEY_F6, XKB_KEY_F6 },
    { 73, XKB_KEY_F7, XKB_KEY_F7 },
    { 74, XKB_KEY_F8, XKB_KEY_F8 },
    { 75, XKB_KEY_F9, XKB_KEY_F9 },
    { 76, XKB_KEY_F10, XKB_KEY_F10 },
    { 77, XKB_KEY_Num_Lock, XKB_KEY_Num_Lock },
    { 78, XKB_KEY_Scroll_Lock, XKB_KEY_Scroll_Lock },
    { 79, XKB_KEY_KP_7, XKB_KEY_KP_7 },
    { 80, XKB_KEY_KP_8, XKB_KEY_KP_8 },
    { 81, XKB_KEY_KP_9, XKB_KEY_KP_9 },
    { 82, XKB_KEY_KP_Subtract, XKB_KEY_KP_Subtract },
    { 83, XKB_KEY_KP_4, XKB_KEY_KP_4 },
    { 84, XKB_KEY_KP_5, XKB_KEY_KP_5 },
    { 85, XKB_KEY_KP_6, XKB_KEY_KP_6 },
    { 86, XKB_KEY_KP_Add, XKB_KEY_KP_Add },
    { 87, XKB_KEY_KP_1, XKB_KEY_KP_1 },
    { 88, XKB_KEY_KP_2, XKB_KEY_KP_2 },
    { 89, XKB_KEY_KP_3, XKB_KEY_KP_3 },
    { 90, XKB_KEY_KP_0, XKB_KEY_KP_0 },
    { 91, XKB_KEY_KP_Decimal, XKB_KEY_KP_Decimal },
    { 95, XKB_KEY_F11, XKB_KEY_F11 },
    { 96, XKB_KEY_F12, XKB_KEY_F12 },
    { 104, XKB_KEY_KP_Enter, XKB_KEY_KP_Enter },
    { 105, XKB_KEY_Control_R, XKB_KEY_Control_R },
    { 106, XKB_KEY_KP_Divide, XKB_KEY_KP_Divide },
    { 107, XKB_KEY_Pause, XKB_KEY_Pause },
    { 108, XKB_KEY_Alt_R, XKB_KEY_Alt_R },
    { 110, XKB_KEY_Home, XKB_KEY_Home },
    { 111, XKB_KEY_Up, XKB_KEY_Up },
    { 112, XKB_KEY_Page_Up, XKB_KEY_Page_Up },
    { 113, XKB_KEY_Left, XKB_KEY_Left },
    { 114, XKB_KEY_Right, XKB_KEY_Right },
    { 115, XKB_KEY_End, XKB_KEY_End },
    { 116, XKB_KEY_Down, XKB_KEY_Down },
    { 117, XKB_KEY_Page_Down, XKB_KEY_Page_Down },
    { 118, XKB_KEY_Insert, XKB_KEY_Insert },
    { 119, XKB_KEY_Delete, XKB_KEY_Delete },
    { 133, XKB_KEY_Super_L, XKB_KEY_Super_L },
    { 134, XKB_KEY_Super_R, XKB_KEY_Super_R },
    { 138, XKB_KEY_ISO_Level3_Shift, XKB_KEY_ISO_Level3_Shift },
};

static const struct key_row *key_row(uint32_t keycode)
{
    for (size_t i = 0; i < sizeof(key_rows) / sizeof(key_rows[0]); i++) {
        if (key_rows[i].keycode == keycode)
            return &key_rows[i];
    }
    return NULL;
}

struct xkb_context *xkb_context_new(enum xkb_context_flags flags)
{
    (void)flags;
    struct xkb_context *c = (struct xkb_context *)xkb_alloc(sizeof(*c));
    if (c)
        c->used = 1;
    return c;
}

void xkb_context_unref(struct xkb_context *context)
{
    (void)context;
}

struct xkb_keymap *xkb_keymap_new_from_string(struct xkb_context *context,
                                              const char *string,
                                              enum xkb_keymap_format format,
                                              enum xkb_keymap_compile_flags flags)
{
    (void)context;
    (void)string;
    (void)format;
    (void)flags;
    struct xkb_keymap *k = (struct xkb_keymap *)xkb_alloc(sizeof(*k));
    if (k)
        k->used = 1;
    return k;
}

void xkb_keymap_unref(struct xkb_keymap *keymap)
{
    (void)keymap;
}

xkb_layout_index_t xkb_keymap_num_layouts(struct xkb_keymap *keymap)
{
    return keymap ? 1 : 0;
}

const char *xkb_keymap_layout_get_name(struct xkb_keymap *keymap,
                                       xkb_layout_index_t idx)
{
    if (!keymap || idx != 0)
        return NULL;
    return "us";
}

xkb_mod_index_t xkb_keymap_mod_get_index(struct xkb_keymap *keymap,
                                         const char *name)
{
    (void)keymap;
    if (str_eq(name, XKB_MOD_NAME_SHIFT))
        return 0;
    if (str_eq(name, XKB_MOD_NAME_CAPS))
        return 1;
    if (str_eq(name, XKB_MOD_NAME_CTRL))
        return 2;
    if (str_eq(name, XKB_VMOD_NAME_ALT))
        return 3;
    if (str_eq(name, XKB_VMOD_NAME_NUM))
        return 4;
    if (str_eq(name, XKB_VMOD_NAME_LEVEL3))
        return 5;
    if (str_eq(name, XKB_VMOD_NAME_SUPER))
        return 6;
    if (str_eq(name, XKB_VMOD_NAME_LEVEL5))
        return 7;
    return XKB_MOD_INVALID;
}

xkb_mod_mask_t xkb_keymap_mod_get_mask(struct xkb_keymap *keymap,
                                       const char *name)
{
    xkb_mod_index_t idx = xkb_keymap_mod_get_index(keymap, name);
    if (idx == XKB_MOD_INVALID)
        return 0;
    return (xkb_mod_mask_t)1 << idx;
}

xkb_level_index_t xkb_keymap_num_levels_for_key(struct xkb_keymap *keymap,
                                                xkb_keycode_t key,
                                                xkb_layout_index_t layout)
{
    (void)keymap;
    (void)layout;
    return key_row(key) ? 2 : 0;
}

int xkb_keymap_key_get_syms_by_level(struct xkb_keymap *keymap,
                                     xkb_keycode_t key,
                                     xkb_layout_index_t layout,
                                     xkb_level_index_t level,
                                     const xkb_keysym_t **syms_out)
{
    static xkb_keysym_t sym;
    const struct key_row *row = key_row(key);
    (void)keymap;
    (void)layout;
    if (!row || level > 1) {
        *syms_out = NULL;
        return 0;
    }
    sym = level ? row->shift_sym : row->sym;
    *syms_out = &sym;
    return 1;
}

int xkb_keymap_key_repeats(struct xkb_keymap *keymap, xkb_keycode_t key)
{
    (void)keymap;
    const struct key_row *row = key_row(key);
    if (!row)
        return 0;
    switch (row->sym) {
    case XKB_KEY_Shift_L:
    case XKB_KEY_Shift_R:
    case XKB_KEY_Control_L:
    case XKB_KEY_Control_R:
    case XKB_KEY_Alt_L:
    case XKB_KEY_Alt_R:
    case XKB_KEY_Super_L:
    case XKB_KEY_Super_R:
    case XKB_KEY_Caps_Lock:
    case XKB_KEY_Num_Lock:
        return 0;
    default:
        return 1;
    }
}

void xkb_keymap_key_for_each(struct xkb_keymap *keymap,
                             xkb_keymap_key_iter_t iter, void *data)
{
    if (!keymap || !iter)
        return;
    for (size_t i = 0; i < sizeof(key_rows) / sizeof(key_rows[0]); i++)
        iter(keymap, key_rows[i].keycode, data);
}

size_t xkb_keymap_key_get_mods_for_level(struct xkb_keymap *keymap,
                                         xkb_keycode_t key,
                                         xkb_layout_index_t layout,
                                         xkb_level_index_t level,
                                         xkb_mod_mask_t *masks_out,
                                         size_t masks_size)
{
    (void)keymap;
    (void)key;
    (void)layout;
    if (!masks_out || masks_size < 1)
        return 0;
    masks_out[0] = level ? MOD_SHIFT : 0;
    return 1;
}

struct xkb_state *xkb_state_new(struct xkb_keymap *keymap)
{
    if (!keymap)
        return NULL;
    struct xkb_state *s = (struct xkb_state *)xkb_alloc(sizeof(*s));
    return s;
}

void xkb_state_unref(struct xkb_state *state)
{
    (void)state;
}

enum xkb_state_component xkb_state_update_mask(struct xkb_state *state,
                                               xkb_mod_mask_t depressed_mods,
                                               xkb_mod_mask_t latched_mods,
                                               xkb_mod_mask_t locked_mods,
                                               xkb_layout_index_t depressed_layout,
                                               xkb_layout_index_t latched_layout,
                                               xkb_layout_index_t locked_layout)
{
    (void)depressed_layout;
    (void)latched_layout;
    (void)locked_layout;
    if (!state)
        return (enum xkb_state_component)0;
    state->depressed = depressed_mods;
    state->latched = latched_mods;
    state->locked = locked_mods;
    return (enum xkb_state_component)(XKB_STATE_MODS_DEPRESSED |
                                      XKB_STATE_MODS_LATCHED |
                                      XKB_STATE_MODS_LOCKED |
                                      XKB_STATE_MODS_EFFECTIVE);
}

int xkb_state_key_get_syms(struct xkb_state *state, xkb_keycode_t key,
                           const xkb_keysym_t **syms_out)
{
    static xkb_keysym_t sym;
    const struct key_row *row = key_row(key);
    if (!row) {
        *syms_out = NULL;
        return 0;
    }
    xkb_mod_mask_t mods = state ? (state->depressed | state->latched | state->locked) : 0;
    int level = (mods & MOD_SHIFT) ? 1 : 0;
    if ((mods & MOD_CAPS) && row->sym >= XKB_KEY_a && row->sym <= XKB_KEY_z)
        level = !level;
    sym = level ? row->shift_sym : row->sym;
    *syms_out = &sym;
    return 1;
}

xkb_level_index_t xkb_state_key_get_level(struct xkb_state *state,
                                          xkb_keycode_t key,
                                          xkb_layout_index_t layout)
{
    (void)layout;
    if (!key_row(key))
        return 0;
    xkb_mod_mask_t mods = state ? (state->depressed | state->latched | state->locked) : 0;
    return (mods & MOD_SHIFT) ? 1 : 0;
}

int xkb_keysym_to_utf8(xkb_keysym_t keysym, char *buffer, size_t size)
{
    uint32_t cp = xkb_keysym_to_utf32(keysym);
    if (!cp || !buffer || size < 2)
        return 0;
    if (cp < 0x80) {
        buffer[0] = (char)cp;
        buffer[1] = 0;
        return 1;
    }
    if (cp < 0x800 && size >= 3) {
        buffer[0] = (char)(0xC0 | (cp >> 6));
        buffer[1] = (char)(0x80 | (cp & 0x3F));
        buffer[2] = 0;
        return 2;
    }
    if (size >= 4) {
        buffer[0] = (char)(0xE0 | (cp >> 12));
        buffer[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        buffer[2] = (char)(0x80 | (cp & 0x3F));
        buffer[3] = 0;
        return 3;
    }
    return 0;
}

uint32_t xkb_keysym_to_utf32(xkb_keysym_t keysym)
{
    if (keysym >= 0x20 && keysym <= 0x7e)
        return keysym;
    if (keysym >= 0xa0 && keysym <= 0xff)
        return keysym;
    if ((keysym & 0xff000000) == 0x01000000)
        return keysym & 0x00ffffff;
    return 0;
}

struct xkb_compose_table *
xkb_compose_table_new_from_locale(struct xkb_context *context,
                                  const char *locale,
                                  enum xkb_compose_compile_flags flags)
{
    (void)context;
    (void)locale;
    (void)flags;
    struct xkb_compose_table *t = (struct xkb_compose_table *)xkb_alloc(sizeof(*t));
    if (t)
        t->used = 1;
    return t;
}

void xkb_compose_table_unref(struct xkb_compose_table *table)
{
    (void)table;
}

struct xkb_compose_state *
xkb_compose_state_new(struct xkb_compose_table *table,
                      enum xkb_compose_state_flags flags)
{
    (void)table;
    (void)flags;
    struct xkb_compose_state *s = (struct xkb_compose_state *)xkb_alloc(sizeof(*s));
    if (s)
        s->used = 1;
    return s;
}

void xkb_compose_state_unref(struct xkb_compose_state *state)
{
    (void)state;
}

void xkb_compose_state_reset(struct xkb_compose_state *state)
{
    (void)state;
}

enum xkb_compose_feed_result
xkb_compose_state_feed(struct xkb_compose_state *state, xkb_keysym_t keysym)
{
    (void)state;
    (void)keysym;
    return XKB_COMPOSE_FEED_IGNORED;
}

enum xkb_compose_status
xkb_compose_state_get_status(struct xkb_compose_state *state)
{
    (void)state;
    return XKB_COMPOSE_NOTHING;
}

xkb_keysym_t xkb_compose_state_get_one_sym(struct xkb_compose_state *state)
{
    (void)state;
    return XKB_KEY_NoSymbol;
}
