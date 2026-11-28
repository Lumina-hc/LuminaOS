#ifndef XKBCOMMON_COMPOSE_H
#define XKBCOMMON_COMPOSE_H

#include <xkbcommon/xkbcommon.h>

#ifdef __cplusplus
extern "C" {
#endif

enum xkb_compose_compile_flags {
    XKB_COMPOSE_COMPILE_NO_FLAGS = 0
};

enum xkb_compose_state_flags {
    XKB_COMPOSE_STATE_NO_FLAGS = 0
};

enum xkb_compose_status {
    XKB_COMPOSE_NOTHING,
    XKB_COMPOSE_COMPOSING,
    XKB_COMPOSE_COMPOSED,
    XKB_COMPOSE_CANCELLED
};

enum xkb_compose_feed_result {
    XKB_COMPOSE_FEED_IGNORED,
    XKB_COMPOSE_FEED_ACCEPTED
};

struct xkb_compose_table;
struct xkb_compose_state;

struct xkb_compose_table *
xkb_compose_table_new_from_locale(struct xkb_context *context,
                                  const char *locale,
                                  enum xkb_compose_compile_flags flags);
void xkb_compose_table_unref(struct xkb_compose_table *table);

struct xkb_compose_state *
xkb_compose_state_new(struct xkb_compose_table *table,
                      enum xkb_compose_state_flags flags);
void xkb_compose_state_unref(struct xkb_compose_state *state);
void xkb_compose_state_reset(struct xkb_compose_state *state);
enum xkb_compose_feed_result
xkb_compose_state_feed(struct xkb_compose_state *state, xkb_keysym_t keysym);
enum xkb_compose_status
xkb_compose_state_get_status(struct xkb_compose_state *state);
xkb_keysym_t xkb_compose_state_get_one_sym(struct xkb_compose_state *state);

#ifdef __cplusplus
}
#endif

#endif
