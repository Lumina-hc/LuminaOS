#ifndef WAYLAND_CURSOR_H
#define WAYLAND_CURSOR_H

#include <stdint.h>
#include <wayland-client.h>

#ifdef __cplusplus
extern "C" {
#endif

struct wl_cursor_image {
    uint32_t width;
    uint32_t height;
    uint32_t hotspot_x;
    uint32_t hotspot_y;
    uint32_t delay;
    struct wl_buffer *buffer;
};

struct wl_cursor {
    unsigned int image_count;
    struct wl_cursor_image **images;
    char *name;
};

struct wl_cursor_theme;

struct wl_cursor_theme *wl_cursor_theme_load(const char *name, int size,
                                             struct wl_shm *shm);
void wl_cursor_theme_destroy(struct wl_cursor_theme *theme);
struct wl_cursor *wl_cursor_theme_get_cursor(struct wl_cursor_theme *theme,
                                             const char *name);
struct wl_buffer *wl_cursor_image_get_buffer(struct wl_cursor_image *image);

static inline int wl_cursor_frame(struct wl_cursor *cursor, uint32_t time)
{
    (void)cursor;
    (void)time;
    return 0;
}

static inline int wl_cursor_frame_and_duration(struct wl_cursor *cursor,
                                               uint32_t time,
                                               uint32_t *duration)
{
    (void)cursor;
    (void)time;
    if (duration)
        *duration = 0;
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif
