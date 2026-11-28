/* wl_list / wl_array, allocation-free helpers for the LuminaOS shim. */

#include <wayland-util.h>

#define UTIL_SYS_SBRK 0

extern void *wl_shim_alloc(size_t n);
extern void wl_shim_free(void *p);

void wl_list_init(struct wl_list *list)
{
    list->prev = list;
    list->next = list;
}

void wl_list_insert(struct wl_list *list, struct wl_list *elm)
{
    elm->prev = list;
    elm->next = list->next;
    list->next = elm;
    elm->next->prev = elm;
}

void wl_list_remove(struct wl_list *elm)
{
    elm->prev->next = elm->next;
    elm->next->prev = elm->prev;
    elm->next = elm->prev = elm;
}

int wl_list_length(const struct wl_list *list)
{
    int n = 0;
    for (const struct wl_list *p = list->next; p != list; p = p->next)
        n++;
    return n;
}

int wl_list_empty(const struct wl_list *list)
{
    return list->next == list;
}

void wl_list_insert_list(struct wl_list *list, struct wl_list *other)
{
    if (wl_list_empty(other))
        return;
    other->next->prev = list;
    other->prev->next = list->next;
    list->next->prev = other->prev;
    list->next = other->next;
    wl_list_init(other);
}

void wl_array_init(struct wl_array *array)
{
    array->data = NULL;
    array->size = 0;
    array->alloc = 0;
}

void wl_array_release(struct wl_array *array)
{
    wl_shim_free(array->data);
    wl_array_init(array);
}

void *wl_array_add(struct wl_array *array, size_t size)
{
    size_t need = array->size + size;
    if (need > array->alloc) {
        size_t alloc = array->alloc ? array->alloc : 16;
        while (alloc < need)
            alloc *= 2;
        void *data = wl_shim_alloc(alloc);
        if (!data)
            return NULL;
        if (array->data) {
            for (size_t i = 0; i < array->size; i++)
                ((char *)data)[i] = ((char *)array->data)[i];
        }
        array->data = data;
        array->alloc = alloc;
    }
    void *p = (char *)array->data + array->size;
    array->size = need;
    return p;
}

int wl_array_copy(struct wl_array *array, struct wl_array *source)
{
    void *p = wl_array_add(array, source->size);
    if (!p)
        return -1;
    for (size_t i = 0; i < source->size; i++)
        ((char *)p)[i] = ((char *)source->data)[i];
    return 0;
}
