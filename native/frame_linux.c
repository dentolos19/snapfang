// Moves, resizes, minimizes, and closes a window that has to draw its own title bar, because GNOME on Wayland draws none.
// Blood cannot do this yet (https://github.com/anomalyco/blood/issues/1901), and does not give out what Wayland needs for
// it. Blood hands every object it listens to over to `wl_proxy_add_listener`, so the one below stands in for the one of
// libwayland, notes the objects of the main window, and passes everything on.
#define _GNU_SOURCE
#include "tray.h"
#include <dlfcn.h>
#include <string.h>

struct wl_proxy;
struct wl_array { size_t size, alloc; void *data; };
typedef void (*Handler)(void);
typedef void (*ButtonHandler)(void *, struct wl_proxy *, uint32_t, uint32_t, uint32_t, uint32_t);
typedef void (*ConfigureHandler)(void *, struct wl_proxy *, int32_t, int32_t, struct wl_array *);
typedef void (*CloseHandler)(void *, struct wl_proxy *);

// Places in the protocols of Wayland, which never change.
enum { POINTER_BUTTON = 3, POINTER_HANDLERS = 9, TOPLEVEL_CONFIGURE = 0, TOPLEVEL_CLOSE = 1, STATE_MAXIMIZED = 1 };
enum { SHOW_MENU = 4, MOVE = 5, RESIZE = 6, SET_MAXIMIZED = 9, UNSET_MAXIMIZED = 10, SET_MINIMIZED = 13 };

// Blood opens the main window first, and knows it by the pointer that it gives to all its listeners.
static void *main_window;
static struct wl_proxy *toplevel, *seat, *last_seat;
static uint32_t press;
static bool is_decorated, is_maximized;
static Handler pointer_handlers[POINTER_HANDLERS], toplevel_handlers[2];
static ButtonHandler on_button;
static ConfigureHandler on_configure;
static CloseHandler on_close;

static struct {
    int (*add)(struct wl_proxy *, Handler *, void *);
    const char *(*class_of)(struct wl_proxy *);
    uint32_t (*version)(struct wl_proxy *);
    struct wl_proxy *(*send)(struct wl_proxy *, uint32_t, const void *, uint32_t, uint32_t, ...);
} wayland;

static void note_button(void *window, struct wl_proxy *pointer, uint32_t serial, uint32_t time, uint32_t button, uint32_t is_down) {
    if (window == main_window && is_down) press = serial;
    on_button(window, pointer, serial, time, button, is_down);
}

static void note_configure(void *window, struct wl_proxy *top, int32_t w, int32_t h, struct wl_array *states) {
    is_maximized = false;
    for (size_t i = 0; i < states->size / sizeof(uint32_t); i++) {
        if (((const uint32_t *)states->data)[i] == STATE_MAXIMIZED) is_maximized = true;
    }
    on_configure(window, top, w, h, states);
}

__attribute__((visibility("default"))) int wl_proxy_add_listener(struct wl_proxy *proxy, Handler *handlers, void *window) {
    if (!wayland.add) {
        wayland.class_of = dlsym(RTLD_NEXT, "wl_proxy_get_class");
        wayland.version = dlsym(RTLD_NEXT, "wl_proxy_get_version");
        wayland.send = dlsym(RTLD_NEXT, "wl_proxy_marshal_flags");
        wayland.add = dlsym(RTLD_NEXT, "wl_proxy_add_listener");
    }
    const char *class = wayland.class_of(proxy);
    if (strcmp(class, "wl_seat") == 0) {
        last_seat = proxy;
    } else if (strcmp(class, "wl_pointer") == 0) {
        // Every window of Blood has the same handlers.
        memcpy(pointer_handlers, handlers, sizeof(pointer_handlers));
        on_button = (ButtonHandler)handlers[POINTER_BUTTON];
        pointer_handlers[POINTER_BUTTON] = (Handler)note_button;
        handlers = pointer_handlers;
    } else if (strcmp(class, "xdg_toplevel") == 0 && (!main_window || window == main_window)) {
        // Every window has a seat of its own, and got it right before this. Showing a hidden window makes a new toplevel.
        if (!main_window) main_window = window, seat = last_seat;
        toplevel = proxy;
        on_configure = (ConfigureHandler)handlers[TOPLEVEL_CONFIGURE];
        on_close = (CloseHandler)handlers[TOPLEVEL_CLOSE];
        toplevel_handlers[TOPLEVEL_CONFIGURE] = (Handler)note_configure;
        toplevel_handlers[TOPLEVEL_CLOSE] = handlers[TOPLEVEL_CLOSE];
        handlers = toplevel_handlers;
    } else if (strcmp(class, "zxdg_toplevel_decoration_v1") == 0 && window == main_window) {
        // Only desktops that draw title bars have these, and Blood asks them for one.
        is_decorated = true;
    }
    return wayland.add(proxy, handlers, window);
}

int32_t snapfang_frame_state(void) {
    if (!main_window || is_decorated) return 0;
    return is_maximized ? 2 : 1;
}

void snapfang_frame_act(int32_t act, int32_t x, int32_t y) {
    if (!toplevel || !seat) return;
    uint32_t version = wayland.version(toplevel);
    switch (act) {
        case 0: wayland.send(toplevel, MOVE, NULL, version, 0, seat, press); break;
        case 1: wayland.send(toplevel, SHOW_MENU, NULL, version, 0, seat, press, x, y); break;
        case 2: wayland.send(toplevel, SET_MINIMIZED, NULL, version, 0); break;
        case 3: wayland.send(toplevel, is_maximized ? UNSET_MAXIMIZED : SET_MAXIMIZED, NULL, version, 0); break;
        // As if the desktop had asked for it.
        case 4: on_close(main_window, toplevel); break;
        default: wayland.send(toplevel, RESIZE, NULL, version, 0, seat, press, (uint32_t)(act - FRAME_EDGE)); break;
    }
}
