// The tray icon is a StatusNotifierItem and its menu a com.canonical.dbusmenu, both over D-Bus. The keys come from X11.
#define _GNU_SOURCE
#include "tray.h"
#include <dlfcn.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// The thread that waits for keys writes it too.
static _Atomic int32_t chosen = -1;

#if __has_include(<dbus/dbus.h>) && __has_include(<dbus/dbus-arch-deps.h>)
#include <dbus/dbus.h>
#include <stdio.h>

// Asks Blood to link libdbus, which package.blood lists as optional.
static const char dbus_library[] __attribute__((used, section(".blood.deplibs"), aligned(1))) = "dbus-1";

#define APP_NAME "me.dennise.snapfang"
#define WATCHER "org.kde.StatusNotifierWatcher"
#define ITEM "org.kde.StatusNotifierItem"
#define ITEM_PATH "/StatusNotifierItem"
#define MENU "com.canonical.dbusmenu"
#define MENU_PATH "/Menu"
#define PROPERTIES "org.freedesktop.DBus.Properties"
#define MAX_LINES 16
// Menu items carry one more than their code, because 0 is the menu itself. Separators count up from here.
#define FIRST_SEPARATOR 1000

static DBusConnection *bus;
static bool is_shown;
static bool is_recording;
static char tip[96] = "Snapfang";
static char menu_text[512];
static dbus_uint32_t revision = 1;
static struct { dbus_int32_t id; char label[64]; } lines[MAX_LINES];
static int line_count;

static DBusConnection *connect_bus(void) {
    DBusConnection *found = dbus_bus_get_private(DBUS_BUS_SESSION, NULL);
    if (found) dbus_connection_set_exit_on_disconnect(found, FALSE);
    return found;
}

int32_t snapfang_tray_send(int32_t code) {
    DBusConnection *own = connect_bus();
    if (!own) return 0;
    // Does not wait for an answer, because the other one may be busy with a capture.
    bool is_running = dbus_bus_name_has_owner(own, APP_NAME, NULL);
    if (is_running) {
        DBusMessage *call = dbus_message_new_method_call(APP_NAME, ITEM_PATH, APP_NAME, "Send");
        dbus_message_append_args(call, DBUS_TYPE_INT32, &code, DBUS_TYPE_INVALID);
        dbus_message_set_no_reply(call, TRUE);
        dbus_connection_send(own, call, NULL);
        dbus_connection_flush(own);
        dbus_message_unref(call);
    }
    dbus_connection_close(own);
    dbus_connection_unref(own);
    return is_running;
}

static void send_message(DBusMessage *message) {
    dbus_connection_send(bus, message, NULL);
    dbus_message_unref(message);
}

static void add_to_tray(void) {
    const char *name = dbus_bus_get_unique_name(bus);
    DBusMessage *call = dbus_message_new_method_call(WATCHER, "/StatusNotifierWatcher", WATCHER, "RegisterStatusNotifierItem");
    dbus_message_append_args(call, DBUS_TYPE_STRING, &name, DBUS_TYPE_INVALID);
    dbus_message_set_no_reply(call, TRUE);
    send_message(call);
}

void snapfang_tray_open(void) {
    bus = connect_bus();
    if (!bus) return;
    dbus_bus_request_name(bus, APP_NAME, DBUS_NAME_FLAG_DO_NOT_QUEUE, NULL);
    // The tray can start after the app, or start again.
    dbus_bus_add_match(bus, "type='signal',sender='org.freedesktop.DBus',member='NameOwnerChanged',arg0='" WATCHER "'", NULL);
    is_shown = dbus_bus_name_has_owner(bus, WATCHER, NULL);
    if (is_shown) add_to_tray();
}

int32_t snapfang_tray_is_shown(void) {
    return is_shown;
}

static void add_variant(DBusMessageIter *to, int type, const char *signature, const void *value) {
    DBusMessageIter variant;
    dbus_message_iter_open_container(to, DBUS_TYPE_VARIANT, signature, &variant);
    dbus_message_iter_append_basic(&variant, type, value);
    dbus_message_iter_close_container(to, &variant);
}

static void add_pixmap(DBusMessageIter *to) {
    dbus_int32_t size = TRAY_ICON_SIZE;
    uint8_t bytes[TRAY_ICON_SIZE * TRAY_ICON_SIZE * 4];
    const uint8_t *start = bytes;
    for (int i = 0; i < size * size; i++) {
        uint32_t pixel = tray_pixel(i % size, i / size, is_recording);
        for (int part = 0; part < 4; part++) bytes[i * 4 + part] = (uint8_t)(pixel >> (24 - part * 8));
    }
    DBusMessageIter icons, icon, data;
    dbus_message_iter_open_container(to, DBUS_TYPE_ARRAY, "(iiay)", &icons);
    dbus_message_iter_open_container(&icons, DBUS_TYPE_STRUCT, NULL, &icon);
    dbus_message_iter_append_basic(&icon, DBUS_TYPE_INT32, &size);
    dbus_message_iter_append_basic(&icon, DBUS_TYPE_INT32, &size);
    dbus_message_iter_open_container(&icon, DBUS_TYPE_ARRAY, "y", &data);
    dbus_message_iter_append_fixed_array(&data, DBUS_TYPE_BYTE, &start, sizeof(bytes));
    dbus_message_iter_close_container(&icon, &data);
    dbus_message_iter_close_container(&icons, &icon);
    dbus_message_iter_close_container(to, &icons);
}

static const struct { const char *owner, *name, *signature, *text; dbus_uint32_t number; } properties[] = {
    {ITEM, "Category", "s", "ApplicationStatus", 0},
    {ITEM, "Id", "s", "snapfang", 0},
    {ITEM, "Title", "s", "Snapfang", 0},
    {ITEM, "Status", "s", "Active", 0},
    {ITEM, "IconName", "s", "", 0},
    {ITEM, "IconPixmap", "a(iiay)", NULL, 0},
    {ITEM, "ToolTip", "(sa(iiay)ss)", NULL, 0},
    {ITEM, "ItemIsMenu", "b", NULL, 1},
    {ITEM, "Menu", "o", MENU_PATH, 0},
    {MENU, "Version", "u", NULL, 3},
    {MENU, "TextDirection", "s", "ltr", 0},
    {MENU, "Status", "s", "normal", 0},
};
#define PROPERTY_COUNT (sizeof(properties) / sizeof(properties[0]))

static void add_property(DBusMessageIter *to, size_t i) {
    const char *signature = properties[i].signature, *empty = "", *shown = tip;
    if (properties[i].text) {
        add_variant(to, signature[0], signature, &properties[i].text);
    } else if (signature[1] == 0) {
        add_variant(to, signature[0], signature, &properties[i].number);
    } else {
        DBusMessageIter variant, about, icons;
        dbus_message_iter_open_container(to, DBUS_TYPE_VARIANT, signature, &variant);
        if (signature[0] == 'a') {
            add_pixmap(&variant);
        } else {
            dbus_message_iter_open_container(&variant, DBUS_TYPE_STRUCT, NULL, &about);
            dbus_message_iter_append_basic(&about, DBUS_TYPE_STRING, &empty);
            dbus_message_iter_open_container(&about, DBUS_TYPE_ARRAY, "(iiay)", &icons);
            dbus_message_iter_close_container(&about, &icons);
            dbus_message_iter_append_basic(&about, DBUS_TYPE_STRING, &shown);
            dbus_message_iter_append_basic(&about, DBUS_TYPE_STRING, &empty);
            dbus_message_iter_close_container(&variant, &about);
        }
        dbus_message_iter_close_container(to, &variant);
    }
}

static DBusMessage *answer_properties(DBusMessage *call) {
    const char *owner = "", *name = "";
    DBusMessage *reply = dbus_message_new_method_return(call);
    DBusMessageIter to, all, entry;
    dbus_message_iter_init_append(reply, &to);
    if (dbus_message_is_method_call(call, PROPERTIES, "GetAll")
        && dbus_message_get_args(call, NULL, DBUS_TYPE_STRING, &owner, DBUS_TYPE_INVALID)) {
        dbus_message_iter_open_container(&to, DBUS_TYPE_ARRAY, "{sv}", &all);
        for (size_t i = 0; i < PROPERTY_COUNT; i++) {
            if (strcmp(owner, properties[i].owner) != 0) continue;
            dbus_message_iter_open_container(&all, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
            dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &properties[i].name);
            add_property(&entry, i);
            dbus_message_iter_close_container(&all, &entry);
        }
        dbus_message_iter_close_container(&to, &all);
        return reply;
    }
    if (dbus_message_is_method_call(call, PROPERTIES, "Get")
        && dbus_message_get_args(call, NULL, DBUS_TYPE_STRING, &owner, DBUS_TYPE_STRING, &name, DBUS_TYPE_INVALID)) {
        for (size_t i = 0; i < PROPERTY_COUNT; i++) {
            if (strcmp(owner, properties[i].owner) != 0 || strcmp(name, properties[i].name) != 0) continue;
            add_property(&to, i);
            return reply;
        }
    }
    dbus_message_unref(reply);
    return dbus_message_new_error(call, DBUS_ERROR_UNKNOWN_PROPERTY, "No such property.");
}

static void add_line(DBusMessageIter *to, int i, bool is_layout);

// Adds an item with one property and, for a layout, its children: `(ia{sv})` or `(ia{sv}av)`.
// The menu itself is item 0, and all lines are its children.
static void add_item(DBusMessageIter *to, dbus_int32_t id, const char *name, const char *value, bool is_layout) {
    DBusMessageIter item, all, entry, children, child;
    dbus_message_iter_open_container(to, DBUS_TYPE_STRUCT, NULL, &item);
    dbus_message_iter_append_basic(&item, DBUS_TYPE_INT32, &id);
    dbus_message_iter_open_container(&item, DBUS_TYPE_ARRAY, "{sv}", &all);
    dbus_message_iter_open_container(&all, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &name);
    add_variant(&entry, DBUS_TYPE_STRING, "s", &value);
    dbus_message_iter_close_container(&all, &entry);
    dbus_message_iter_close_container(&item, &all);
    if (is_layout) {
        dbus_message_iter_open_container(&item, DBUS_TYPE_ARRAY, "v", &children);
        for (int i = 0; id == 0 && i < line_count; i++) {
            dbus_message_iter_open_container(&children, DBUS_TYPE_VARIANT, "(ia{sv}av)", &child);
            add_line(&child, i, true);
            dbus_message_iter_close_container(&children, &child);
        }
        dbus_message_iter_close_container(&item, &children);
    }
    dbus_message_iter_close_container(to, &item);
}

static void add_line(DBusMessageIter *to, int i, bool is_layout) {
    bool is_separator = lines[i].id >= FIRST_SEPARATOR;
    add_item(to, lines[i].id, is_separator ? "type" : "label", is_separator ? "separator" : lines[i].label, is_layout);
}

static void add_menu(DBusMessageIter *to, bool is_layout) {
    add_item(to, 0, "children-display", "submenu", is_layout);
}

// Reads the `isvu` of a menu event.
static void take_event(DBusMessageIter *from) {
    dbus_int32_t id;
    const char *event;
    if (dbus_message_iter_get_arg_type(from) != DBUS_TYPE_INT32) return;
    dbus_message_iter_get_basic(from, &id);
    if (!dbus_message_iter_next(from) || dbus_message_iter_get_arg_type(from) != DBUS_TYPE_STRING) return;
    dbus_message_iter_get_basic(from, &event);
    if (id > 0 && id < FIRST_SEPARATOR && strcmp(event, "clicked") == 0) chosen = id - 1;
}

static DBusMessage *answer_menu(DBusMessage *call) {
    const char *member = dbus_message_get_member(call);
    DBusMessage *reply = dbus_message_new_method_return(call);
    DBusMessageIter to, from, list, event;
    dbus_bool_t needs_update = FALSE;
    dbus_message_iter_init_append(reply, &to);
    dbus_message_iter_init(call, &from);
    if (strcmp(member, "GetLayout") == 0) {
        dbus_message_iter_append_basic(&to, DBUS_TYPE_UINT32, &revision);
        add_menu(&to, true);
    } else if (strcmp(member, "GetGroupProperties") == 0) {
        dbus_message_iter_open_container(&to, DBUS_TYPE_ARRAY, "(ia{sv})", &list);
        add_menu(&list, false);
        for (int i = 0; i < line_count; i++) add_line(&list, i, false);
        dbus_message_iter_close_container(&to, &list);
    } else if (strcmp(member, "Event") == 0) {
        take_event(&from);
    } else if (strcmp(member, "AboutToShow") == 0) {
        dbus_message_iter_append_basic(&to, DBUS_TYPE_BOOLEAN, &needs_update);
    } else if (strcmp(member, "EventGroup") == 0 || strcmp(member, "AboutToShowGroup") == 0) {
        if (member[0] == 'E' && dbus_message_iter_get_arg_type(&from) == DBUS_TYPE_ARRAY) {
            dbus_message_iter_recurse(&from, &list);
            for (; dbus_message_iter_get_arg_type(&list) == DBUS_TYPE_STRUCT; dbus_message_iter_next(&list)) {
                dbus_message_iter_recurse(&list, &event);
                take_event(&event);
            }
        }
        // The items that could not be found, and for AboutToShowGroup the ones that changed as well.
        for (int i = member[0] == 'E'; i < 2; i++) {
            dbus_message_iter_open_container(&to, DBUS_TYPE_ARRAY, "i", &list);
            dbus_message_iter_close_container(&to, &list);
        }
    } else {
        dbus_message_unref(reply);
        return dbus_message_new_error(call, DBUS_ERROR_UNKNOWN_METHOD, "No such method.");
    }
    return reply;
}

static void handle(DBusMessage *message) {
    const char *name, *old, *now;
    if (dbus_message_is_signal(message, DBUS_INTERFACE_DBUS, "NameOwnerChanged")) {
        if (!dbus_message_get_args(message, NULL, DBUS_TYPE_STRING, &name, DBUS_TYPE_STRING, &old,
                                   DBUS_TYPE_STRING, &now, DBUS_TYPE_INVALID)) return;
        is_shown = now[0] != 0;
        if (is_shown) add_to_tray();
        return;
    }
    if (dbus_message_get_type(message) != DBUS_MESSAGE_TYPE_METHOD_CALL) return;
    DBusMessage *reply;
    int32_t code;
    if (dbus_message_is_method_call(message, APP_NAME, "Send")
        && dbus_message_get_args(message, NULL, DBUS_TYPE_INT32, &code, DBUS_TYPE_INVALID)) {
        chosen = code;
        reply = dbus_message_new_method_return(message);
    } else if (dbus_message_has_interface(message, PROPERTIES)) {
        reply = answer_properties(message);
    } else if (dbus_message_has_interface(message, MENU)) {
        reply = answer_menu(message);
    } else {
        reply = dbus_message_new_error(message, DBUS_ERROR_UNKNOWN_METHOD, "No such method.");
    }
    send_message(reply);
}

static void copy_text(char *to, size_t size, const uint8_t *bytes, size_t len) {
    snprintf(to, size, "%.*s", (int)len, (const char *)bytes);
}

void snapfang_tray_set(const uint8_t *menu, size_t menu_len, const uint8_t *title, size_t title_len, int32_t recording) {
    if (!bus) return;
    char next_menu[sizeof(menu_text)], time[32];
    copy_text(next_menu, sizeof(next_menu), menu, menu_len);
    copy_text(time, sizeof(time), title, title_len);
    snprintf(tip, sizeof(tip), recording ? "Snapfang is recording: %s" : "Snapfang", time);
    is_recording = recording != 0;
    send_message(dbus_message_new_signal(ITEM_PATH, ITEM, "NewToolTip"));
    if (strcmp(next_menu, menu_text) == 0) return;
    send_message(dbus_message_new_signal(ITEM_PATH, ITEM, "NewIcon"));
    strcpy(menu_text, next_menu);
    line_count = 0;
    char *rest = NULL;
    for (char *line = strtok_r(next_menu, "\n", &rest); line && line_count < MAX_LINES; line = strtok_r(NULL, "\n", &rest)) {
        char *label;
        long code = strtol(line, &label, 10);
        bool is_separator = label == line;
        lines[line_count].id = is_separator ? FIRST_SEPARATOR + line_count : (dbus_int32_t)code + 1;
        snprintf(lines[line_count].label, sizeof(lines[0].label), "%s", is_separator ? "" : label + 1);
        line_count++;
    }
    revision++;
    dbus_int32_t root = 0;
    DBusMessage *changed = dbus_message_new_signal(MENU_PATH, MENU, "LayoutUpdated");
    dbus_message_append_args(changed, DBUS_TYPE_UINT32, &revision, DBUS_TYPE_INT32, &root, DBUS_TYPE_INVALID);
    send_message(changed);
}

int32_t snapfang_tray_poll(void) {
    if (bus) {
        dbus_connection_read_write(bus, 0);
        for (DBusMessage *message; (message = dbus_connection_pop_message(bus)); dbus_message_unref(message)) handle(message);
        dbus_connection_flush(bus);
    }
    return atomic_exchange(&chosen, -1);
}

#else
// Built without the D-Bus headers: no tray, and every start is a Snapfang of its own.
int32_t snapfang_tray_send(int32_t code) { (void)code; return 0; }
void snapfang_tray_open(void) {}
int32_t snapfang_tray_is_shown(void) { return 0; }
void snapfang_tray_set(const uint8_t *menu, size_t menu_len, const uint8_t *title, size_t title_len, int32_t is_recording) {
    (void)menu, (void)menu_len, (void)title, (void)title_len, (void)is_recording;
}
int32_t snapfang_tray_poll(void) { return atomic_exchange(&chosen, -1); }
#endif

// Keys that work from any app on X11. Loading Xlib by hand and the shape of its types are adapted from SpatterShot,
// https://github.com/ahmethacibalgil/spattershot, MIT License, Copyright (c) 2026 Ahmet Faruk Hacıbalgil.
typedef struct _XDisplay Display;
typedef union {
    int type;
    struct {
        int type;
        unsigned long serial;
        int send_event;
        Display *display;
        unsigned long window, root, subwindow, time;
        int x, y, x_root, y_root;
        unsigned int state, keycode;
        int same_screen;
    } key;
    long pad[24];
} XEvent;
typedef int (*ErrorHandler)(Display *, void *);

enum { KEY_PRESS = 2, KEY_RELEASE = 3 };
enum { SHIFT = 1 << 0, CAPS_LOCK = 1 << 1, CONTROL = 1 << 2, ALT = 1 << 3, NUM_LOCK = 1 << 4, SUPER = 1 << 6, ANY_MODIFIER = 1 << 15 };

static struct {
    Display *(*open)(const char *);
    int (*close)(Display *);
    unsigned long (*root)(Display *);
    unsigned char (*keycode)(Display *, unsigned long);
    int (*grab)(Display *, int, unsigned int, unsigned long, int, int, int);
    int (*ungrab)(Display *, int, unsigned int, unsigned long);
    int (*pending)(Display *);
    int (*next)(Display *, XEvent *);
    int (*sync)(Display *, int);
    int (*socket)(Display *);
    int (*join_repeats)(Display *, int, int *);
    ErrorHandler (*on_error)(ErrorHandler);
} x11;

// Only one thread uses it at a time: `watcher` while that runs, and otherwise the one that starts and stops it.
static Display *display;
static struct { int32_t code; unsigned int keycode, mods; } grabs[8];
static int grab_count;
static pthread_t watcher;
static bool is_watching;
static int wake[2];
static bool is_refused;

static int on_refusal(Display *from, void *error) {
    (void)error;
    if (from == display) is_refused = true;
    return 0;
}

static void *watch_keys(void *nothing) {
    (void)nothing;
    unsigned int held = 0;
    struct pollfd from[2] = {{.fd = x11.socket(display), .events = POLLIN}, {.fd = wake[0], .events = POLLIN}};
    for (;;) {
        // Xlib may already have read events that the socket no longer shows.
        while (x11.pending(display)) {
            XEvent event;
            x11.next(display, &event);
            if (event.type == KEY_RELEASE && event.key.keycode == held) held = 0;
            // A held key repeats, and would stop the recording it has just started.
            if (event.type != KEY_PRESS || event.key.keycode == held) continue;
            // The rest of the state is Caps Lock, Num Lock, the mouse buttons, and the layout.
            unsigned int mods = event.key.state & (SHIFT | CONTROL | ALT | SUPER);
            for (int i = 0; i < grab_count; i++) {
                if (grabs[i].keycode != event.key.keycode || grabs[i].mods != mods) continue;
                held = grabs[i].keycode;
                chosen = grabs[i].code;
            }
        }
        if (poll(from, 2, -1) < 0) continue;
        if (from[1].revents) {
            char byte;
            if (read(wake[0], &byte, 1) == 1) return NULL;
        }
        if (from[0].revents & (POLLERR | POLLHUP)) {
            // Xlib would end the app when it is used without its server.
            display = NULL;
            return NULL;
        }
    }
}

static void stop_watching(void) {
    if (!is_watching) return;
    if (write(wake[1], "", 1) == 1) pthread_join(watcher, NULL);
    is_watching = false;
}

static void close_x11(void) {
    // Xlib ends the app from the thread that notices a lost server.
    if (is_watching && pthread_equal(pthread_self(), watcher)) return;
    stop_watching();
    if (!display) return;
    x11.ungrab(display, 0, ANY_MODIFIER, x11.root(display));
    x11.close(display);
    display = NULL;
}

int32_t snapfang_has_x11_keys(void) {
    static bool is_tried, is_found;
    if (is_tried) return is_found;
    is_tried = true;
    // On Wayland, X11 only sees the keys of X11 apps. Blood opens its window by the same rule.
    const char *wayland = getenv("WAYLAND_DISPLAY");
    if (wayland && wayland[0]) return 0;
    void *library = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!library) library = dlopen("libX11.so", RTLD_NOW | RTLD_LOCAL);
    if (!library) return 0;
    if (!(x11.open = dlsym(library, "XOpenDisplay")) || !(x11.close = dlsym(library, "XCloseDisplay"))
        || !(x11.root = dlsym(library, "XDefaultRootWindow")) || !(x11.keycode = dlsym(library, "XKeysymToKeycode"))
        || !(x11.grab = dlsym(library, "XGrabKey")) || !(x11.ungrab = dlsym(library, "XUngrabKey"))
        || !(x11.pending = dlsym(library, "XPending")) || !(x11.next = dlsym(library, "XNextEvent"))
        || !(x11.sync = dlsym(library, "XSync")) || !(x11.socket = dlsym(library, "XConnectionNumber"))
        || !(x11.join_repeats = dlsym(library, "XkbSetDetectableAutoRepeat"))
        || !(x11.on_error = dlsym(library, "XSetErrorHandler"))) return 0;
    if (pipe2(wake, O_CLOEXEC) != 0) return 0;
    display = x11.open(NULL);
    if (!display) return 0;
    // Without this, a held key looks like one that is pressed again and again.
    x11.join_repeats(display, 1, NULL);
    atexit(close_x11);
    return is_found = true;
}

// Asks for a key with and without Caps Lock and Num Lock. Returns false when another app has it.
static bool grab_key(unsigned int keycode, unsigned int mods) {
    static const unsigned int locks[] = {0, CAPS_LOCK, NUM_LOCK, CAPS_LOCK | NUM_LOCK};
    unsigned long root = x11.root(display);
    is_refused = false;
    // 1 stands for GrabModeAsync, which does not hold up other keys.
    for (int i = 0; i < 4; i++) x11.grab(display, (int)keycode, mods | locks[i], root, 0, 1, 1);
    x11.sync(display, 0);
    if (!is_refused) return true;
    // This leaves the grabs of other apps alone.
    for (int i = 0; i < 4; i++) x11.ungrab(display, (int)keycode, mods | locks[i], root);
    return false;
}

// shortcut: the keys stay where they were when the layout changes, bind them again on MappingNotify if that matters.
uint32_t snapfang_bind_x11_keys(const uint8_t *keys, size_t keys_len) {
    if (!snapfang_has_x11_keys()) return 0;
    stop_watching();
    // The thread may have found the server gone.
    if (!display) return 0;
    x11.ungrab(display, 0, ANY_MODIFIER, x11.root(display));
    char text[256] = {0}, *next = text;
    memcpy(text, keys, keys_len < sizeof(text) ? keys_len : sizeof(text) - 1);
    uint32_t bound = 0;
    ErrorHandler before = x11.on_error(on_refusal);
    grab_count = 0;
    for (int line = 0; line < 8 && *next; line++) {
        int32_t code = (int32_t)strtol(next, &next, 10);
        unsigned int keycode = x11.keycode(display, strtoul(next, &next, 10));
        unsigned long held = strtoul(next, &next, 10);
        if (*next) next++;
        unsigned int mods = (held & 1 ? CONTROL : 0) | (held & 2 ? SHIFT : 0) | (held & 4 ? ALT : 0) | (held & 8 ? SUPER : 0);
        // Two names can stand for one key, such as 1 and & on a French keyboard. X11 lets an app ask for its own twice.
        bool is_free = keycode != 0;
        for (int i = 0; i < grab_count; i++) is_free = is_free && !(grabs[i].keycode == keycode && grabs[i].mods == mods);
        if (!is_free || !grab_key(keycode, mods)) continue;
        grabs[grab_count].code = code, grabs[grab_count].keycode = keycode, grabs[grab_count++].mods = mods;
        bound |= 1u << line;
    }
    // Without this, keys that were given back stay taken until Xlib next talks to the server.
    x11.sync(display, 0);
    x11.on_error(before);
    is_watching = bound && pthread_create(&watcher, NULL, watch_keys, NULL) == 0;
    return is_watching ? bound : 0;
}

float snapfang_main_display_height(void) { return 0.0f; }

// src/capture.blood runs a tool instead.
int32_t snapfang_capture_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self, int32_t *out_w, int32_t *out_h) {
    (void)x, (void)y, (void)w, (void)h, (void)exclude_self, (void)out_w, (void)out_h;
    return 0;
}

int32_t snapfang_capture_copy(uint8_t *rgba, size_t rgba_len) {
    (void)rgba, (void)rgba_len;
    return 0;
}

// src/output.blood runs `gio` instead.
int32_t snapfang_trash(const uint8_t *path, size_t path_len) {
    (void)path, (void)path_len;
    return 0;
}

int32_t snapfang_copy_png(const uint8_t *png, size_t png_len) {
    (void)png, (void)png_len;
    return 0;
}

void snapfang_open_terminal(void) {}

void snapfang_take_keys(const uint8_t *keys, size_t keys_len) {
    (void)keys, (void)keys_len;
}

void snapfang_video_open(const uint8_t *path, size_t path_len, double from, double to, int32_t w, int32_t h) {
    (void)path, (void)path_len, (void)from, (void)to, (void)w, (void)h;
}

int32_t snapfang_video_frame(uint8_t *rgba, size_t rgba_len, double *at) {
    (void)rgba, (void)rgba_len, (void)at;
    return -2;
}

void snapfang_video_close(void) {}

// Only Windows records, trims, and reads videos in here. src/record.blood and src/video.blood run a tool instead.
void snapfang_record_start(const uint8_t *path, size_t path_len, int32_t x, int32_t y, int32_t w, int32_t h) {
    (void)path, (void)path_len, (void)x, (void)y, (void)w, (void)h;
}

void snapfang_trim_start(const uint8_t *path, size_t path_len, const uint8_t *to_path, size_t to_path_len, double from, double to) {
    (void)path, (void)path_len, (void)to_path, (void)to_path_len, (void)from, (void)to;
}

int32_t snapfang_job_is_running(void) { return 0; }

int32_t snapfang_job_stop(void) { return -1; }

int32_t snapfang_video_peek(const uint8_t *path, size_t path_len, double at, int32_t *w, int32_t *h, double *seconds) {
    (void)path, (void)path_len, (void)at, (void)w, (void)h, (void)seconds;
    return 0;
}

// src/scroll.blood runs `xdotool` instead.
int32_t snapfang_can_scroll(void) { return 0; }

int32_t snapfang_scroll_down(int32_t x, int32_t y, int32_t notches) {
    (void)x, (void)y, (void)notches;
    return 0;
}
