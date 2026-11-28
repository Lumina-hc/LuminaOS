/*
 * wayland-egl / wayland-cursor stubs for the LuminaOS Wayland shim.
 *
 * There is no EGL and no Xcursor theme loader in LuminaOS; the compositor
 * draws the pointer itself, so cursor lookups return NULL (SDL treats that as
 * "no system cursor available" and keeps going).
 */

#include <wayland-egl.h>
#include <wayland-cursor.h>
#include <stddef.h>

struct wl_egl_window {
    struct wl_surface *surface;
    int width;
    int height;
};

static struct wl_egl_window egl_window;

struct wl_egl_window *wl_egl_window_create(struct wl_surface *surface,
                                           int width, int height)
{
    egl_window.surface = surface;
    egl_window.width = width;
    egl_window.height = height;
    return &egl_window;
}

void wl_egl_window_destroy(struct wl_egl_window *egl_window)
{
    (void)egl_window;
}

void wl_egl_window_resize(struct wl_egl_window *egl_window, int width,
                          int height, int dx, int dy)
{
    (void)dx;
    (void)dy;
    if (!egl_window)
        return;
    egl_window->width = width;
    egl_window->height = height;
}

void wl_egl_window_get_attached_size(struct wl_egl_window *egl_window,
                                     int *width, int *height)
{
    if (width)
        *width = egl_window ? egl_window->width : 0;
    if (height)
        *height = egl_window ? egl_window->height : 0;
}

struct wl_cursor_theme *wl_cursor_theme_load(const char *name, int size,
                                             struct wl_shm *shm)
{
    (void)name;
    (void)size;
    (void)shm;
    return NULL;
}

void wl_cursor_theme_destroy(struct wl_cursor_theme *theme)
{
    (void)theme;
}

struct wl_cursor *wl_cursor_theme_get_cursor(struct wl_cursor_theme *theme,
                                             const char *name)
{
    (void)theme;
    (void)name;
    return NULL;
}

struct wl_buffer *wl_cursor_image_get_buffer(struct wl_cursor_image *image)
{
    return image ? image->buffer : NULL;
}
