#ifndef WAYLAND_CLIENT_CORE_H
#define WAYLAND_CLIENT_CORE_H

#include <stdarg.h>
#include <stdint.h>
#include <wayland-util.h>

#ifdef __cplusplus
extern "C" {
#endif

struct wl_display;
struct wl_proxy;
struct wl_event_queue;

enum wl_iterator_result {
    WL_ITERATOR_STOP,
    WL_ITERATOR_CONTINUE
};

union wl_argument {
    int32_t i;
    uint32_t u;
    wl_fixed_t f;
    const char *s;
    struct wl_object *o;
    uint32_t n;
    struct wl_array *a;
    int32_t h;
};

typedef int (*wl_dispatcher_func_t)(const void *, void *, uint32_t,
                                    const struct wl_message *,
                                    union wl_argument *);

typedef void (*wl_log_func_t)(const char *, va_list);

struct wl_event_queue *wl_display_create_queue(struct wl_display *display);
void wl_event_queue_destroy(struct wl_event_queue *queue);

struct wl_display *wl_display_connect(const char *name);
struct wl_display *wl_display_connect_to_fd(int fd);
void wl_display_disconnect(struct wl_display *display);
int wl_display_get_fd(struct wl_display *display);
int wl_display_dispatch(struct wl_display *display);
int wl_display_dispatch_queue(struct wl_display *display,
                              struct wl_event_queue *queue);
int wl_display_dispatch_queue_pending(struct wl_display *display,
                                      struct wl_event_queue *queue);
int wl_display_dispatch_pending(struct wl_display *display);
int wl_display_prepare_read(struct wl_display *display);
int wl_display_prepare_read_queue(struct wl_display *display,
                                  struct wl_event_queue *queue);
int wl_display_read_events(struct wl_display *display);
void wl_display_cancel_read(struct wl_display *display);
int wl_display_get_error(struct wl_display *display);
int wl_display_flush(struct wl_display *display);
int wl_display_roundtrip(struct wl_display *display);
int wl_display_roundtrip_queue(struct wl_display *display,
                               struct wl_event_queue *queue);

struct wl_proxy *wl_proxy_create(struct wl_proxy *factory,
                                 const struct wl_interface *interface);
void wl_proxy_marshal(struct wl_proxy *proxy, uint32_t opcode, ...);
struct wl_proxy *wl_proxy_marshal_constructor(struct wl_proxy *proxy,
                                              uint32_t opcode,
                                              const struct wl_interface *interface,
                                              ...);
struct wl_proxy *wl_proxy_marshal_constructor_versioned(struct wl_proxy *proxy,
                                                        uint32_t opcode,
                                                        const struct wl_interface *interface,
                                                        uint32_t version, ...);
struct wl_proxy *wl_proxy_marshal_flags(struct wl_proxy *proxy, uint32_t opcode,
                                        const struct wl_interface *interface,
                                        uint32_t version, uint32_t flags, ...);
struct wl_proxy *wl_proxy_marshal_array_flags(struct wl_proxy *proxy,
                                              uint32_t opcode,
                                              const struct wl_interface *interface,
                                              uint32_t version, uint32_t flags,
                                              union wl_argument *args);
void wl_proxy_destroy(struct wl_proxy *proxy);
int wl_proxy_add_listener(struct wl_proxy *proxy, void (**implementation)(void),
                          void *data);
void wl_proxy_set_user_data(struct wl_proxy *proxy, void *user_data);
void *wl_proxy_get_user_data(struct wl_proxy *proxy);
uint32_t wl_proxy_get_version(struct wl_proxy *proxy);
uint32_t wl_proxy_get_id(struct wl_proxy *proxy);
const char *wl_proxy_get_class(struct wl_proxy *proxy);
void wl_proxy_set_queue(struct wl_proxy *proxy, struct wl_event_queue *queue);
void *wl_proxy_create_wrapper(void *proxy);
void wl_proxy_wrapper_destroy(void *proxy_wrapper);
void wl_proxy_set_tag(struct wl_proxy *proxy, const char *const *tag);
const char *const *wl_proxy_get_tag(struct wl_proxy *proxy);

void wl_log_set_handler_client(wl_log_func_t handler);

#ifdef __cplusplus
}
#endif

#endif
