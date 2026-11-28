#ifndef WAYLAND_UTIL_H
#define WAYLAND_UTIL_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WL_EXPORT
#define WL_EXPORT
#endif
#ifndef WL_PRIVATE
#define WL_PRIVATE
#endif
#ifndef WL_DEPRECATED
#define WL_DEPRECATED
#endif

#define WL_MARSHAL_FLAG_DESTROY (1u << 0)

struct wl_message {
    const char *name;
    const char *signature;
    const struct wl_interface **types;
};

struct wl_interface {
    const char *name;
    int version;
    int method_count;
    const struct wl_message *methods;
    int event_count;
    const struct wl_message *events;
};

struct wl_list {
    struct wl_list *prev;
    struct wl_list *next;
};

struct wl_array {
    size_t size;
    size_t alloc;
    void *data;
};

typedef int32_t wl_fixed_t;

static inline double wl_fixed_to_double(wl_fixed_t f)
{
    union {
        double d;
        int64_t i;
    } u;
    u.i = ((int64_t)f) << 38;
    return u.d;
}

static inline wl_fixed_t wl_fixed_from_double(double d)
{
    union {
        double d;
        int64_t i;
    } u;
    u.d = d + 6755399441055744.0;
    return (wl_fixed_t)u.i;
}

static inline int wl_fixed_to_int(wl_fixed_t f)
{
    return f / 256;
}

static inline wl_fixed_t wl_fixed_from_int(int i)
{
    return i * 256;
}

#define wl_container_of(ptr, sample, member) \
    (__typeof__(sample))((char *)(ptr) - offsetof(__typeof__(*sample), member))

#define wl_list_for_each(pos, head, member)                          \
    for (pos = wl_container_of((head)->next, pos, member);           \
         &pos->member != (head);                                      \
         pos = wl_container_of(pos->member.next, pos, member))

#define wl_list_for_each_safe(pos, tmp, head, member)                \
    for (pos = wl_container_of((head)->next, pos, member),           \
         tmp = wl_container_of((pos)->member.next, tmp, member);      \
         &pos->member != (head);                                      \
         pos = tmp, tmp = wl_container_of(pos->member.next, tmp, member))

#define wl_list_for_each_reverse(pos, head, member)                  \
    for (pos = wl_container_of((head)->prev, pos, member);           \
         &pos->member != (head);                                      \
         pos = wl_container_of(pos->member.prev, pos, member))

#define wl_array_for_each(pos, array)                                \
    for (pos = (array)->data;                                        \
         (const char *)(pos) < ((const char *)(array)->data + (array)->size); \
         (pos)++)

void wl_list_init(struct wl_list *list);
void wl_list_insert(struct wl_list *list, struct wl_list *elm);
void wl_list_remove(struct wl_list *elm);
int wl_list_length(const struct wl_list *list);
int wl_list_empty(const struct wl_list *list);
void wl_list_insert_list(struct wl_list *list, struct wl_list *other);

void wl_array_init(struct wl_array *array);
void wl_array_release(struct wl_array *array);
void *wl_array_add(struct wl_array *array, size_t size);
int wl_array_copy(struct wl_array *array, struct wl_array *source);

#ifdef __cplusplus
}
#endif

#endif
