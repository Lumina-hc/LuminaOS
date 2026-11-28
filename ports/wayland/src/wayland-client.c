/*
 * libwayland-client for LuminaOS.
 *
 * Speaks the Wayland wire protocol over the kernel's object channel syscalls
 * (WL_SYS_CONNECT/SEND/RECV/SEND_FD/SHM_ALLOC/SHM_MAP/DISCONNECT) instead of a
 * unix socket.  Protocol metadata comes from the generated *-protocol.h files,
 * so every request is marshalled through wl_proxy_marshal_flags() and every
 * event is unmarshalled through the interface's signature table.
 */

#include <wayland-client-core.h>
#include <wayland-util.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#define SYS_WL_CONNECT 40
#define SYS_WL_SEND 41
#define SYS_WL_RECV 42
#define SYS_WL_SEND_FD 43
#define SYS_WL_SHM_ALLOC 44
#define SYS_WL_SHM_MAP 45
#define SYS_WL_DISCONNECT 46
#define SYS_SLEEP 20

#define WL_MAX_OBJ 256
#define WL_RX_SIZE 8192
#define WL_MSG_MAX 2048
#define WL_MAX_ARGS 12
#define WL_MAX_POOLS 16
#define WL_MAX_FAKE_FDS 16
#define WL_FAKE_FD_BASE 0x4000
#define WL_ARENA_SIZE (192 * 1024)

static inline long wl_sys(long n, long a1, long a2, long a3, long a4)
{
    long r;
    __asm__ volatile("int $0x80"
                     : "=a"(r)
                     : "a"(n), "D"(a1), "S"(a2), "d"(a3), "c"(a4)
                     : "memory");
    return r;
}

static void wl_zero(void *p, size_t n)
{
    uint8_t *d = (uint8_t *)p;
    while (n--)
        *d++ = 0;
}

static void wl_copy(void *dst, const void *src, size_t n)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    while (n--)
        *d++ = *s++;
}

static size_t wl_strlen(const char *s)
{
    size_t n = 0;
    if (!s)
        return 0;
    while (s[n])
        n++;
    return n;
}

/* ---- bump allocator ---------------------------------------------------- */

static uint8_t wl_arena[WL_ARENA_SIZE];
static size_t wl_arena_used;

static void *wl_alloc(size_t n)
{
    n = (n + 7) & ~(size_t)7;
    if (wl_arena_used + n > WL_ARENA_SIZE)
        return NULL;
    void *p = wl_arena + wl_arena_used;
    wl_arena_used += n;
    wl_zero(p, n);
    return p;
}

void wl_arena_reset(void)
{
    wl_arena_used = 0;
}

void *wl_shim_alloc(size_t n)
{
    return wl_alloc(n);
}

void wl_shim_free(void *p)
{
    (void)p;
}

/* ---- wire helpers ------------------------------------------------------ */

static uint32_t wl_get_u32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void wl_put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* ---- objects ----------------------------------------------------------- */

struct wl_event_queue {
    struct wl_display *display;
};

struct wl_event {
    struct wl_event *next;
    struct wl_proxy *proxy;
    uint32_t opcode;
    uint32_t size;
    uint8_t data[1];
};

struct wl_proxy {
    struct wl_display *display;
    const struct wl_interface *interface;
    uint32_t id;
    uint32_t version;
    void **listener;
    void *listener_data;
    void *user_data;
    const char *const *tag;
    struct wl_event_queue *queue;
    int wrapper;
};

struct wl_display {
    struct wl_proxy proxy;
    int cid;
    int error;
    struct wl_event_queue default_queue;
    struct wl_event_queue *read_queue;
    struct wl_proxy *objs[WL_MAX_OBJ];
    uint8_t used[WL_MAX_OBJ];
    struct wl_event *pending;
    uint8_t rx[WL_RX_SIZE];
    uint32_t rx_len;
};

static struct wl_display *g_display;
static wl_log_func_t g_log_handler;

extern const struct wl_interface wl_display_interface;
extern const struct wl_interface wl_callback_interface;

static void wl_log(const char *fmt, ...)
{
    (void)fmt;
    (void)g_log_handler;
}

static struct wl_proxy *proxy_lookup(struct wl_display *d, uint32_t id)
{
    if (id >= WL_MAX_OBJ || !d->used[id])
        return NULL;
    return d->objs[id];
}

static uint32_t proxy_alloc_id(struct wl_display *d)
{
    for (uint32_t i = 2; i < WL_MAX_OBJ; i++) {
        if (!d->used[i])
            return i;
    }
    return 0;
}

static struct wl_proxy *proxy_new(struct wl_display *d,
                                  const struct wl_interface *iface,
                                  uint32_t version, uint32_t id)
{
    if (!iface)
        return NULL;
    if (!id) {
        id = proxy_alloc_id(d);
        if (!id)
            return NULL;
    }
    struct wl_proxy *p = (struct wl_proxy *)wl_alloc(sizeof(*p));
    if (!p)
        return NULL;
    p->display = d;
    p->interface = iface;
    p->id = id;
    p->version = version ? version : (uint32_t)iface->version;
    p->queue = &d->default_queue;
    d->objs[id] = p;
    d->used[id] = 1;
    return p;
}

static void proxy_free(struct wl_proxy *p)
{
    if (!p)
        return;
    struct wl_display *d = p->display;
    if (d && p->id < WL_MAX_OBJ && d->objs[p->id] == p) {
        d->objs[p->id] = NULL;
        d->used[p->id] = 0;
    }
}

/* ---- shm pools --------------------------------------------------------- */

struct wl_fake_fd {
    int used;
    int size_known;
    int kfd;
    void *map;
    uint32_t size;
};

static struct wl_fake_fd fake_fds[WL_MAX_FAKE_FDS];

static struct wl_fake_fd *fake_fd_get(int fd)
{
    if (fd < WL_FAKE_FD_BASE || fd >= WL_FAKE_FD_BASE + WL_MAX_FAKE_FDS)
        return NULL;
    struct wl_fake_fd *f = &fake_fds[fd - WL_FAKE_FD_BASE];
    return f->used ? f : NULL;
}

int lumina_wl_memfd_create(const char *name, unsigned flags)
{
    (void)name;
    (void)flags;
    for (int i = 0; i < WL_MAX_FAKE_FDS; i++) {
        if (!fake_fds[i].used) {
            fake_fds[i].used = 1;
            fake_fds[i].size_known = 0;
            fake_fds[i].kfd = -1;
            fake_fds[i].map = NULL;
            fake_fds[i].size = 0;
            return WL_FAKE_FD_BASE + i;
        }
    }
    return -1;
}

int lumina_wl_close_fd(int fd)
{
    struct wl_fake_fd *f = fake_fd_get(fd);
    if (!f)
        return -1;
    f->used = 0;
    f->map = NULL;
    f->kfd = -1;
    return 0;
}

int lumina_wl_ftruncate(int fd, long size)
{
    struct wl_fake_fd *f = fake_fd_get(fd);
    if (!f || size <= 0)
        return -1;
    f->size = (uint32_t)size;
    f->size_known = 1;
    return 0;
}

void *lumina_wl_map_fd(int fd)
{
    struct wl_fake_fd *f = fake_fd_get(fd);
    if (!f)
        return NULL;
    if (!f->map) {
        if (!f->size_known || !g_display)
            return NULL;
        int kfd = (int)wl_sys(SYS_WL_SHM_ALLOC, g_display->cid, f->size, 0, 0);
        if (kfd < 0)
            return NULL;
        void *map = (void *)wl_sys(SYS_WL_SHM_MAP, g_display->cid, kfd, 0, 0);
        if (!map)
            return NULL;
        f->kfd = kfd;
        f->map = map;
    }
    return f->map;
}

int lumina_wl_owns_fd(int fd)
{
    return fake_fd_get(fd) != NULL || fd == 100;
}

static int read_events(struct wl_display *d);

int lumina_wl_poll_fd(int fd, int timeout_ms)
{
    struct wl_display *d = g_display;
    long waited = 0;
    if (!d || d->cid != fd)
        return -1;
    for (;;) {
        if (d->error)
            return 1;
        if (d->pending || d->rx_len)
            return 1;
        read_events(d);
        if (d->pending || d->rx_len || d->error)
            return 1;
        if (timeout_ms == 0)
            return 0;
        wl_sys(SYS_SLEEP, 1, 0, 0, 0);
        waited++;
        if (timeout_ms > 0 && waited >= timeout_ms)
            return 0;
    }
}

int lumina_wl_poll(void)
{
    struct wl_display *d = g_display;
    if (!d)
        return 0;
    if (d->pending || d->rx_len)
        return 1;
    read_events(d);
    return d->pending != NULL || d->rx_len != 0;
}

static int shm_pool_create(struct wl_proxy *shm, int fd, int32_t size)
{
    struct wl_fake_fd *f = fake_fd_get(fd);
    uint32_t want = f && f->size_known ? f->size : (uint32_t)(size > 0 ? size : 0);
    if (!want)
        return -1;

    int kfd = (int)wl_sys(SYS_WL_SHM_ALLOC, shm->display->cid, want, 0, 0);
    if (kfd < 0)
        return -1;
    void *map = (void *)wl_sys(SYS_WL_SHM_MAP, shm->display->cid, kfd, 0, 0);
    if (!map)
        return -1;

    if (f) {
        f->kfd = kfd;
        f->map = map;
        f->size = want;
    }
    return kfd;
}

/* ---- marshalling ------------------------------------------------------- */

static int put_string(uint8_t *buf, uint32_t *len, const char *s)
{
    uint32_t n = (uint32_t)wl_strlen(s) + 1;
    if (!s)
        n = 0;
    if (*len + 4 + ((n + 3) & ~3u) > WL_MSG_MAX)
        return -1;
    wl_put_u32(buf + *len, n);
    *len += 4;
    if (n) {
        wl_copy(buf + *len, s, n);
        for (uint32_t i = n; i & 3; i++)
            buf[*len + i] = 0;
        *len += (n + 3) & ~3u;
    }
    return 0;
}

static struct wl_proxy *marshal(struct wl_proxy *proxy, uint32_t opcode,
                                const struct wl_interface *iface,
                                uint32_t version, uint32_t flags,
                                union wl_argument *args)
{
    if (!proxy || !proxy->display)
        return NULL;
    struct wl_display *d = proxy->display;
    const struct wl_message *msg;
    if ((int)opcode >= proxy->interface->method_count)
        return NULL;
    msg = &proxy->interface->methods[opcode];

    uint8_t buf[WL_MSG_MAX];
    wl_zero(buf, 8);
    uint32_t len = 8;
    wl_put_u32(buf, proxy->id);
    wl_put_u32(buf + 4, 0);

    struct wl_proxy *created = NULL;
    int ai = 0;
    for (const char *sig = msg->signature; *sig; sig++) {
        char c = *sig;
        if (c == '?') {
            sig++;
            c = *sig;
        }
        union wl_argument *a = &args[ai++];
        switch (c) {
        case 'i':
        case 'f':
            wl_put_u32(buf + len, (uint32_t)a->i);
            len += 4;
            break;
        case 'u':
            wl_put_u32(buf + len, a->u);
            len += 4;
            break;
        case 'h': {
            int fd = a->h;
            struct wl_fake_fd *f = fake_fd_get(fd);
            if (f && f->size_known && f->kfd < 0)
                f->kfd = shm_pool_create(proxy, fd, (int32_t)f->size);
            if (f && f->kfd >= 0)
                wl_sys(SYS_WL_SEND_FD, d->cid, f->kfd, 0, 0);
            else if (fd > 0)
                wl_sys(SYS_WL_SEND_FD, d->cid, fd, 0, 0);
            break;
        }
        case 's':
            if (put_string(buf, &len, a->s) < 0)
                return NULL;
            break;
        case 'o':
            wl_put_u32(buf + len, a->o ? ((struct wl_proxy *)a->o)->id : 0);
            len += 4;
            break;
        case 'n': {
            struct wl_proxy *np = (struct wl_proxy *)a->o;
            if (!np && iface)
                np = proxy_new(d, iface, version, 0);
            if (!np) {
                wl_put_u32(buf + len, 0);
                len += 4;
                break;
            }
            wl_put_u32(buf + len, np->id);
            len += 4;
            created = np;
            break;
        }
        case 'a': {
            struct wl_array *arr = a->a;
            uint32_t n = arr ? (uint32_t)arr->size : 0;
            uint32_t pad = (n + 3) & ~3u;
            if (len + 4 + pad > WL_MSG_MAX)
                return NULL;
            wl_put_u32(buf + len, n);
            len += 4;
            if (n) {
                wl_copy(buf + len, arr->data, n);
                for (uint32_t i = n; i < pad; i++)
                    buf[len + i] = 0;
                len += pad;
            }
            break;
        }
        default:
            return NULL;
        }
    }

    if (len + 4 > WL_MSG_MAX)
        return NULL;
    wl_put_u32(buf + 4, (uint32_t)((len << 16) | (opcode & 0xFFFFu)));
    wl_sys(SYS_WL_SEND, d->cid, (long)buf, len, 0);

    if (created && iface) {
        if (created->version > (uint32_t)iface->version)
            created->version = (uint32_t)iface->version;
        if (version)
            created->version = version;
        created->queue = proxy->queue;
    }

    if (flags & WL_MARSHAL_FLAG_DESTROY) {
        proxy_free(proxy);
        if (created)
            return created;
        return NULL;
    }
    return created;
}

static void args_from_varargs(union wl_argument *args, const char *signature,
                              va_list *ap)
{
    int ai = 0;
    for (const char *sig = signature; *sig && ai < WL_MAX_ARGS; sig++) {
        char c = *sig;
        if (c == '?') {
            sig++;
            c = *sig;
        }
        switch (c) {
        case 'i':
            args[ai++].i = va_arg(*ap, int32_t);
            break;
        case 'u':
            args[ai++].u = va_arg(*ap, uint32_t);
            break;
        case 'f':
            args[ai++].i = va_arg(*ap, wl_fixed_t);
            break;
        case 'h':
            args[ai++].h = va_arg(*ap, int32_t);
            break;
        case 's':
            args[ai++].s = va_arg(*ap, const char *);
            break;
        case 'o':
        case 'n':
            args[ai++].o = va_arg(*ap, struct wl_object *);
            break;
        case 'a':
            args[ai++].a = va_arg(*ap, struct wl_array *);
            break;
        default:
            return;
        }
    }
}

struct wl_proxy *wl_proxy_marshal_flags(struct wl_proxy *proxy, uint32_t opcode,
                                        const struct wl_interface *interface,
                                        uint32_t version, uint32_t flags, ...)
{
    if (!proxy || (int)opcode >= proxy->interface->method_count)
        return NULL;
    union wl_argument args[WL_MAX_ARGS];
    wl_zero(args, sizeof(args));
    va_list ap;
    va_start(ap, flags);
    args_from_varargs(args, proxy->interface->methods[opcode].signature, &ap);
    va_end(ap);
    return marshal(proxy, opcode, interface, version, flags, args);
}

struct wl_proxy *wl_proxy_marshal_array_flags(struct wl_proxy *proxy,
                                              uint32_t opcode,
                                              const struct wl_interface *interface,
                                              uint32_t version, uint32_t flags,
                                              union wl_argument *args)
{
    return marshal(proxy, opcode, interface, version, flags, args);
}

void wl_proxy_marshal(struct wl_proxy *proxy, uint32_t opcode, ...)
{
    union wl_argument args[WL_MAX_ARGS];
    wl_zero(args, sizeof(args));
    va_list ap;
    va_start(ap, opcode);
    args_from_varargs(args, proxy->interface->methods[opcode].signature, &ap);
    va_end(ap);
    marshal(proxy, opcode, NULL, 0, 0, args);
}

struct wl_proxy *wl_proxy_marshal_constructor(struct wl_proxy *proxy,
                                              uint32_t opcode,
                                              const struct wl_interface *interface,
                                              ...)
{
    union wl_argument args[WL_MAX_ARGS];
    wl_zero(args, sizeof(args));
    va_list ap;
    va_start(ap, interface);
    args_from_varargs(args, proxy->interface->methods[opcode].signature, &ap);
    va_end(ap);
    return marshal(proxy, opcode, interface, 0, 0, args);
}

struct wl_proxy *wl_proxy_marshal_constructor_versioned(struct wl_proxy *proxy,
                                                        uint32_t opcode,
                                                        const struct wl_interface *interface,
                                                        uint32_t version, ...)
{
    union wl_argument args[WL_MAX_ARGS];
    wl_zero(args, sizeof(args));
    va_list ap;
    va_start(ap, version);
    args_from_varargs(args, proxy->interface->methods[opcode].signature, &ap);
    va_end(ap);
    return marshal(proxy, opcode, interface, version, 0, args);
}

struct wl_proxy *wl_proxy_create(struct wl_proxy *factory,
                                 const struct wl_interface *interface)
{
    if (!factory)
        return NULL;
    return proxy_new(factory->display, interface, (uint32_t)interface->version, 0);
}

void wl_proxy_destroy(struct wl_proxy *proxy)
{
    proxy_free(proxy);
}

int wl_proxy_add_listener(struct wl_proxy *proxy, void (**implementation)(void),
                          void *data)
{
    if (!proxy || !implementation)
        return -1;
    proxy->listener = (void **)implementation;
    proxy->listener_data = data;
    return 0;
}

void wl_proxy_set_user_data(struct wl_proxy *proxy, void *user_data)
{
    if (proxy)
        proxy->user_data = user_data;
}

void *wl_proxy_get_user_data(struct wl_proxy *proxy)
{
    return proxy ? proxy->user_data : NULL;
}

uint32_t wl_proxy_get_version(struct wl_proxy *proxy)
{
    return proxy ? proxy->version : 0;
}

uint32_t wl_proxy_get_id(struct wl_proxy *proxy)
{
    return proxy ? proxy->id : 0;
}

const char *wl_proxy_get_class(struct wl_proxy *proxy)
{
    return proxy && proxy->interface ? proxy->interface->name : NULL;
}

void wl_proxy_set_queue(struct wl_proxy *proxy, struct wl_event_queue *queue)
{
    if (proxy) {
        proxy->queue = queue ? queue : &proxy->display->default_queue;
    }
}

void *wl_proxy_create_wrapper(void *proxy)
{
    struct wl_proxy *p = (struct wl_proxy *)proxy;
    if (!p)
        return NULL;
    struct wl_proxy *w = (struct wl_proxy *)wl_alloc(sizeof(*w));
    if (!w)
        return NULL;
    *w = *p;
    w->wrapper = 1;
    return w;
}

void wl_proxy_wrapper_destroy(void *proxy_wrapper)
{
    (void)proxy_wrapper;
}

void wl_proxy_set_tag(struct wl_proxy *proxy, const char *const *tag)
{
    if (proxy)
        proxy->tag = tag;
}

const char *const *wl_proxy_get_tag(struct wl_proxy *proxy)
{
    return proxy ? proxy->tag : NULL;
}

/* ---- display ----------------------------------------------------------- */

struct wl_display *wl_display_connect(const char *name)
{
    (void)name;
    if (g_display)
        return g_display;
    long cid = wl_sys(SYS_WL_CONNECT, 0, 0, 0, 0);
    if (cid < 0)
        return NULL;
    struct wl_display *d = (struct wl_display *)wl_alloc(sizeof(*d));
    if (!d) {
        wl_sys(SYS_WL_DISCONNECT, cid, 0, 0, 0);
        return NULL;
    }
    d->cid = (int)cid;
    d->default_queue.display = d;
    d->proxy.display = d;
    d->proxy.interface = &wl_display_interface;
    d->proxy.id = 1;
    d->proxy.version = 1;
    d->proxy.queue = &d->default_queue;
    d->objs[1] = &d->proxy;
    d->used[1] = 1;
    g_display = d;
    return d;
}

struct wl_display *wl_display_connect_to_fd(int fd)
{
    (void)fd;
    return wl_display_connect(NULL);
}

void wl_display_disconnect(struct wl_display *display)
{
    if (!display)
        return;
    wl_sys(SYS_WL_DISCONNECT, display->cid, 0, 0, 0);
    if (g_display == display)
        g_display = NULL;
}

int wl_display_get_fd(struct wl_display *display)
{
    return display ? display->cid : -1;
}

int wl_display_get_error(struct wl_display *display)
{
    return display ? display->error : -1;
}

int wl_display_flush(struct wl_display *display)
{
    (void)display;
    return 0;
}

struct wl_event_queue *wl_display_create_queue(struct wl_display *display)
{
    struct wl_event_queue *q = (struct wl_event_queue *)wl_alloc(sizeof(*q));
    if (!q)
        return NULL;
    q->display = display;
    return q;
}

struct wl_event_queue *wl_display_create_queue_with_name(struct wl_display *display,
                                                         const char *name)
{
    (void)name;
    return wl_display_create_queue(display);
}

void wl_event_queue_destroy(struct wl_event_queue *queue)
{
    (void)queue;
}

/* ---- event decoding ---------------------------------------------------- */

static struct wl_event *event_new(struct wl_proxy *proxy, uint32_t opcode,
                                  const uint8_t *data, uint32_t size)
{
    struct wl_event *e = (struct wl_event *)wl_alloc(sizeof(*e) + size);
    if (!e)
        return NULL;
    e->proxy = proxy;
    e->opcode = opcode;
    e->size = size;
    wl_copy(e->data, data, size);
    return e;
}

static void event_push(struct wl_display *d, struct wl_event *e)
{
    e->next = NULL;
    if (!d->pending) {
        d->pending = e;
        return;
    }
    struct wl_event *p = d->pending;
    while (p->next)
        p = p->next;
    p->next = e;
}

static void read_into_events(struct wl_display *d)
{
    for (;;) {
        if (d->rx_len < 8)
            return;
        uint32_t size = wl_get_u32(d->rx + 4) >> 16;
        if (size < 8 || size > d->rx_len)
            return;
        uint32_t id = wl_get_u32(d->rx);
        uint32_t opcode = wl_get_u32(d->rx + 4) & 0xFFFFu;
        struct wl_proxy *p = proxy_lookup(d, id);

        if (p && id == 1 && opcode == 1) {
            /* delete_id: object ids are recycled locally by wl_proxy_destroy(),
               so the id may already belong to a newer proxy. */
        } else if (p && p->listener) {
            struct wl_event *e = event_new(p, opcode, d->rx + 8, size - 8);
            if (e)
                event_push(d, e);
        } else if (p && id == 1 && opcode == 0) {
            d->error = 1;
        }

        uint32_t rest = d->rx_len - size;
        for (uint32_t i = 0; i < rest; i++)
            d->rx[i] = d->rx[size + i];
        d->rx_len = rest;
    }
}

static int read_events(struct wl_display *d)
{
    long n = 0;
    if (d->rx_len < WL_RX_SIZE)
        n = wl_sys(SYS_WL_RECV, d->cid, (long)(d->rx + d->rx_len),
                   WL_RX_SIZE - d->rx_len, 0);
    if (n > 0) {
        d->rx_len += (uint32_t)n;
    }
    if (d->rx_len)
        read_into_events(d);
    return d->error ? -1 : (int)n;
}

struct wl_ev_args {
    uint64_t v[WL_MAX_ARGS];
    int count;
};

static void unmarshal(struct wl_event *e, struct wl_ev_args *out,
                      struct wl_array *arrays)
{
    const struct wl_message *msg = &e->proxy->interface->events[e->opcode];
    const uint8_t *p = e->data;
    uint32_t left = e->size;
    int ai = 0;

    out->count = 0;
    for (const char *sig = msg->signature; *sig; sig++) {
        char c = *sig;
        if (c == '?') {
            sig++;
            c = *sig;
        }
        if (left < 4 && c != 's' && c != 'a')
            break;
        switch (c) {
        case 'i':
        case 'f':
            out->v[ai++] = (uint64_t)(uint32_t)wl_get_u32(p);
            p += 4;
            left -= 4;
            break;
        case 'u':
            out->v[ai++] = wl_get_u32(p);
            p += 4;
            left -= 4;
            break;
        case 'h':
            out->v[ai++] = wl_get_u32(p);
            p += 4;
            left -= 4;
            break;
        case 'n':
        case 'o': {
            uint32_t id = wl_get_u32(p);
            p += 4;
            left -= 4;
            out->v[ai++] = (uint64_t)(uintptr_t)proxy_lookup(e->proxy->display, id);
            break;
        }
        case 's': {
            uint32_t n = wl_get_u32(p);
            p += 4;
            left -= 4;
            uint32_t pad = (n + 3) & ~3u;
            out->v[ai++] = n && left >= pad ? (uint64_t)(uintptr_t)p : 0;
            p += pad;
            left -= pad;
            break;
        }
        case 'a': {
            uint32_t n = wl_get_u32(p);
            p += 4;
            left -= 4;
            uint32_t pad = (n + 3) & ~3u;
            struct wl_array *arr = &arrays[ai];
            arr->size = n;
            arr->alloc = n;
            arr->data = left >= pad ? (void *)p : NULL;
            out->v[ai++] = (uint64_t)(uintptr_t)arr;
            p += pad;
            left -= pad;
            break;
        }
        default:
            return;
        }
    }
    out->count = ai;
}

static void invoke(struct wl_event *e)
{
    struct wl_proxy *proxy = e->proxy;
    if (!proxy->listener || (int)e->opcode >= proxy->interface->event_count)
        return;
    void (*fn)(void) = (void (*)(void))proxy->listener[e->opcode];
    if (!fn)
        return;

    struct wl_ev_args a;
    struct wl_array arrays[WL_MAX_ARGS];
    wl_zero(&a, sizeof(a));
    wl_zero(arrays, sizeof(arrays));
    unmarshal(e, &a, arrays);

    typedef void (*invoke_fn)(void *, void *, uint64_t, uint64_t, uint64_t,
                              uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    invoke_fn f = (invoke_fn)fn;
    f(proxy->listener_data, proxy, a.v[0], a.v[1], a.v[2], a.v[3], a.v[4],
      a.v[5], a.v[6], a.v[7]);
}

static int dispatch_queue(struct wl_display *d, struct wl_event_queue *queue)
{
    int dispatched = 0;
    struct wl_event **pp = &d->pending;
    while (*pp) {
        struct wl_event *e = *pp;
        if (e->proxy->queue != queue) {
            pp = &e->next;
            continue;
        }
        *pp = e->next;
        invoke(e);
        dispatched++;
    }
    return dispatched;
}

int wl_display_dispatch_pending(struct wl_display *display)
{
    if (!display)
        return -1;
    return dispatch_queue(display, &display->default_queue);
}

int wl_display_dispatch_queue_pending(struct wl_display *display,
                                      struct wl_event_queue *queue)
{
    if (!display)
        return -1;
    return dispatch_queue(display, queue ? queue : &display->default_queue);
}

int wl_display_prepare_read_queue(struct wl_display *display,
                                  struct wl_event_queue *queue)
{
    if (!display)
        return -1;
    display->read_queue = queue ? queue : &display->default_queue;
    return 0;
}

int wl_display_prepare_read(struct wl_display *display)
{
    return wl_display_prepare_read_queue(display, NULL);
}

int wl_display_read_events(struct wl_display *display)
{
    if (!display)
        return -1;
    display->read_queue = NULL;
    read_events(display);
    return display->error ? -1 : 0;
}

void wl_display_cancel_read(struct wl_display *display)
{
    if (display)
        display->read_queue = NULL;
}

int wl_display_dispatch_queue(struct wl_display *display,
                              struct wl_event_queue *queue)
{
    if (!display)
        return -1;
    struct wl_event_queue *q = queue ? queue : &display->default_queue;
    for (;;) {
        int n = dispatch_queue(display, q);
        if (n > 0)
            return n;
        if (display->error)
            return -1;
        read_events(display);
        if (display->pending)
            continue;
        wl_sys(SYS_SLEEP, 1, 0, 0, 0);
    }
}

int wl_display_dispatch(struct wl_display *display)
{
    return wl_display_dispatch_queue(display, NULL);
}

/* ---- roundtrip --------------------------------------------------------- */

static int g_rt_done;

struct wl_callback;

static void rt_done(void *data, struct wl_callback *cb, uint32_t serial)
{
    (void)data;
    (void)serial;
    (void)cb;
    g_rt_done = 1;
}

static void (*g_rt_listener[1])(void);

int wl_display_roundtrip_queue(struct wl_display *display,
                               struct wl_event_queue *queue)
{
    if (!display)
        return -1;
    struct wl_event_queue *q = queue ? queue : &display->default_queue;
    struct wl_proxy *cb = wl_proxy_marshal_flags(
        display->objs[1], 0, &wl_callback_interface, 1, 0, NULL);
    if (!cb)
        return -1;
    g_rt_done = 0;
    g_rt_listener[0] = (void (*)(void))rt_done;
    wl_proxy_add_listener(cb, g_rt_listener, NULL);
    wl_proxy_set_queue(cb, q);

    while (!g_rt_done && !display->error) {
        int n = dispatch_queue(display, q);
        if (n > 0)
            continue;
        read_events(display);
        if (!display->pending)
            wl_sys(SYS_SLEEP, 1, 0, 0, 0);
    }
    wl_proxy_destroy(cb);
    return g_rt_done ? 0 : -1;
}

int wl_display_roundtrip(struct wl_display *display)
{
    return wl_display_roundtrip_queue(display, NULL);
}

void wl_log_set_handler_client(wl_log_func_t handler)
{
    g_log_handler = handler;
    (void)wl_log;
}

int wl_display_reconnect(struct wl_display *display)
{
    return display ? 0 : -1;
}
