#ifndef WAYLAND_EGL_H
#define WAYLAND_EGL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct wl_surface;
struct wl_egl_window;

struct wl_egl_window *wl_egl_window_create(struct wl_surface *surface,
                                           int width, int height);
void wl_egl_window_destroy(struct wl_egl_window *egl_window);
void wl_egl_window_resize(struct wl_egl_window *egl_window, int width,
                          int height, int dx, int dy);
void wl_egl_window_get_attached_size(struct wl_egl_window *egl_window,
                                     int *width, int *height);

#ifdef __cplusplus
}
#endif

#endif
