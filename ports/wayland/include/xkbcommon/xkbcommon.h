#ifndef XKBCOMMON_H
#define XKBCOMMON_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t xkb_keysym_t;
typedef uint32_t xkb_keycode_t;
typedef uint32_t xkb_layout_index_t;
typedef uint32_t xkb_level_index_t;
typedef uint32_t xkb_mod_index_t;
typedef uint32_t xkb_mod_mask_t;
typedef uint32_t xkb_led_index_t;
typedef uint32_t xkb_led_mask_t;

#define XKB_KEYCODE_INVALID ((xkb_keycode_t)0xffffffff)
#define XKB_LAYOUT_INVALID ((xkb_layout_index_t)0xffffffff)
#define XKB_LEVEL_INVALID ((xkb_level_index_t)0xffffffff)
#define XKB_MOD_INVALID ((xkb_mod_index_t)0xffffffff)
#define XKB_MOD_NAME_SHIFT "Shift"
#define XKB_MOD_NAME_CAPS "Lock"
#define XKB_MOD_NAME_CTRL "Control"
#define XKB_MOD_NAME_ALT "Mod1"
#define XKB_MOD_NAME_NUM "Mod2"
#define XKB_MOD_NAME_LOGO "Mod4"
#define XKB_VMOD_NAME_ALT "Alt"
#define XKB_VMOD_NAME_SUPER "Super"
#define XKB_VMOD_NAME_LEVEL3 "Level3"
#define XKB_VMOD_NAME_LEVEL5 "Level5"
#define XKB_VMOD_NAME_NUM "Num"
#define XKB_MOD_NAME_MOD3 "Mod3"
#define XKB_MOD_NAME_MOD5 "Mod5"

enum xkb_context_flags {
    XKB_CONTEXT_NO_FLAGS = 0,
    XKB_CONTEXT_NO_DEFAULT_INCLUDES = 1 << 0,
    XKB_CONTEXT_NO_ENVIRONMENT_NAMES = 1 << 1,
    XKB_CONTEXT_NO_SECURE_GETENV = 1 << 2
};

enum xkb_keymap_compile_flags {
    XKB_KEYMAP_COMPILE_NO_FLAGS = 0
};

enum xkb_keymap_format {
    XKB_KEYMAP_FORMAT_TEXT_V1 = 1
};

enum xkb_state_component {
    XKB_STATE_MODS_DEPRESSED = 1 << 0,
    XKB_STATE_MODS_LATCHED = 1 << 1,
    XKB_STATE_MODS_LOCKED = 1 << 2,
    XKB_STATE_MODS_EFFECTIVE = 1 << 3,
    XKB_STATE_LAYOUT_DEPRESSED = 1 << 4,
    XKB_STATE_LAYOUT_LATCHED = 1 << 5,
    XKB_STATE_LAYOUT_LOCKED = 1 << 6,
    XKB_STATE_LAYOUT_EFFECTIVE = 1 << 7,
    XKB_STATE_LEDS = 1 << 8
};

struct xkb_context;
struct xkb_keymap;
struct xkb_state;

typedef void (*xkb_keymap_key_iter_t)(struct xkb_keymap *, xkb_keycode_t, void *);

struct xkb_context *xkb_context_new(enum xkb_context_flags flags);
void xkb_context_unref(struct xkb_context *context);

struct xkb_keymap *xkb_keymap_new_from_string(struct xkb_context *context,
                                              const char *string,
                                              enum xkb_keymap_format format,
                                              enum xkb_keymap_compile_flags flags);
void xkb_keymap_unref(struct xkb_keymap *keymap);
xkb_layout_index_t xkb_keymap_num_layouts(struct xkb_keymap *keymap);
const char *xkb_keymap_layout_get_name(struct xkb_keymap *keymap,
                                       xkb_layout_index_t idx);
xkb_mod_index_t xkb_keymap_mod_get_index(struct xkb_keymap *keymap,
                                         const char *name);
xkb_mod_mask_t xkb_keymap_mod_get_mask(struct xkb_keymap *keymap,
                                       const char *name);
xkb_level_index_t xkb_keymap_num_levels_for_key(struct xkb_keymap *keymap,
                                                xkb_keycode_t key,
                                                xkb_layout_index_t layout);
int xkb_keymap_key_get_syms_by_level(struct xkb_keymap *keymap,
                                     xkb_keycode_t key,
                                     xkb_layout_index_t layout,
                                     xkb_level_index_t level,
                                     const xkb_keysym_t **syms_out);
int xkb_keymap_key_repeats(struct xkb_keymap *keymap, xkb_keycode_t key);
void xkb_keymap_key_for_each(struct xkb_keymap *keymap,
                             xkb_keymap_key_iter_t iter, void *data);
size_t xkb_keymap_key_get_mods_for_level(struct xkb_keymap *keymap,
                                         xkb_keycode_t key,
                                         xkb_layout_index_t layout,
                                         xkb_level_index_t level,
                                         xkb_mod_mask_t *masks_out,
                                         size_t masks_size);

struct xkb_state *xkb_state_new(struct xkb_keymap *keymap);
void xkb_state_unref(struct xkb_state *state);
enum xkb_state_component xkb_state_update_mask(struct xkb_state *state,
                                               xkb_mod_mask_t depressed_mods,
                                               xkb_mod_mask_t latched_mods,
                                               xkb_mod_mask_t locked_mods,
                                               xkb_layout_index_t depressed_layout,
                                               xkb_layout_index_t latched_layout,
                                               xkb_layout_index_t locked_layout);
int xkb_state_key_get_syms(struct xkb_state *state, xkb_keycode_t key,
                           const xkb_keysym_t **syms_out);
xkb_level_index_t xkb_state_key_get_level(struct xkb_state *state,
                                          xkb_keycode_t key,
                                          xkb_layout_index_t layout);

int xkb_keysym_to_utf8(xkb_keysym_t keysym, char *buffer, size_t size);
uint32_t xkb_keysym_to_utf32(xkb_keysym_t keysym);

#ifdef __cplusplus
}
#endif

#include <xkbcommon/xkbcommon-keysyms.h>

#endif
