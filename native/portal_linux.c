// Keys that work from any app on Wayland, screenshots on GNOME, and recordings on GNOME and KDE Plasma. Apps have to ask
// the desktop portal.
// It answers with signals.
#define _GNU_SOURCE
#include "tray.h"
#include <dbus/dbus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wayland-client.h>

#define PORTAL "org.freedesktop.portal.Desktop"
#define PORTAL_PATH "/org/freedesktop/portal/desktop"
#define SHORTCUTS "org.freedesktop.portal.GlobalShortcuts"
#define SCREENCAST "org.freedesktop.portal.ScreenCast"
// The name of the desktop file, which tells the user who asks.
#define APP_ID "snapfang"

enum { UNCHANGED = -1, REFUSED = -2, FIXED = -3 };

// The portal knows an app by its connection, so this one stays open.
static DBusConnection *bus;
static char session[256];
static char wanted[512];
static char found[1024];
static int32_t news = UNCHANGED;
static int32_t pressed = -1;
static dbus_uint32_t change_call, shot_call;
static bool is_shot_done;
static char shot[4096];
static dbus_uint32_t folder_call;
static bool is_folder_done;
static char folder[4096];

// The displays: where they are and how large in points, and how large in pixels.
static struct display { struct wl_proxy *output, *details; int32_t at[2], size[2], pixels[2]; bool is_turned; } displays[16];
static size_t display_count;
static dbus_uint32_t cast_call;
static char cast[256], old_token[256], screen[512];
static int remote = -1;
static bool is_screen_done;

static DBusMessage *portal_call(const char *interface, const char *method) {
    return dbus_message_new_method_call(PORTAL, PORTAL_PATH, interface, method);
}

static dbus_uint32_t send_call(DBusMessage *call) {
    dbus_uint32_t serial = 0;
    dbus_connection_send(bus, call, &serial);
    dbus_connection_flush(bus);
    dbus_message_unref(call);
    return serial;
}

static void open_options(DBusMessageIter *to, DBusMessageIter *options) {
    dbus_message_iter_open_container(to, DBUS_TYPE_ARRAY, "{sv}", options);
}

static void add_option(DBusMessageIter *options, const char *name, int type, const void *value) {
    const char signature[] = {(char)type, 0};
    DBusMessageIter entry, variant;
    dbus_message_iter_open_container(options, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &name);
    dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, signature, &variant);
    dbus_message_iter_append_basic(&variant, type, value);
    dbus_message_iter_close_container(&entry, &variant);
    dbus_message_iter_close_container(options, &entry);
}

static void add_text(DBusMessageIter *options, const char *name, const char *value) {
    add_option(options, name, DBUS_TYPE_STRING, &value);
}

static bool connect_portal(void) {
    static bool is_tried;
    if (is_tried) return bus;
    is_tried = true;
    bus = dbus_bus_get_private(DBUS_BUS_SESSION, NULL);
    if (!bus) return false;
    dbus_connection_set_exit_on_disconnect(bus, FALSE);
    dbus_bus_add_match(bus, "type='signal',sender='" PORTAL "',path_namespace='" PORTAL_PATH "'", NULL);
    // Has to come first. It fails without the desktop file, and the portal then goes by how the app was started.
    DBusMessage *call = portal_call("org.freedesktop.host.portal.Registry", "Register");
    const char *id = APP_ID;
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &id);
    open_options(&to, &options);
    dbus_message_iter_close_container(&to, &options);
    send_call(call);
    return true;
}

// Goes to the value of `name` in an `a{sv}`.
static bool find_value(DBusMessageIter *all, const char *name, int type, DBusMessageIter *value) {
    DBusMessageIter list, entry;
    if (dbus_message_iter_get_arg_type(all) != DBUS_TYPE_ARRAY) return false;
    for (dbus_message_iter_recurse(all, &list); dbus_message_iter_get_arg_type(&list) == DBUS_TYPE_DICT_ENTRY; dbus_message_iter_next(&list)) {
        const char *key;
        dbus_message_iter_recurse(&list, &entry);
        dbus_message_iter_get_basic(&entry, &key);
        if (strcmp(key, name) != 0 || !dbus_message_iter_next(&entry)) continue;
        dbus_message_iter_recurse(&entry, value);
        return dbus_message_iter_get_arg_type(value) == type;
    }
    return false;
}

static void copy_value(DBusMessageIter *all, const char *name, char *to, size_t size) {
    DBusMessageIter value;
    const char *text = "";
    if (find_value(all, name, DBUS_TYPE_STRING, &value)) dbus_message_iter_get_basic(&value, &text);
    snprintf(to, size, "%s", text);
}

// Keeps an `a(sa{sv})` as a line for each key: its code, a space, and how the desktop calls the key.
static void take_shortcuts(DBusMessageIter *all) {
    DBusMessageIter list, item;
    size_t len = 0;
    found[0] = 0;
    for (dbus_message_iter_recurse(all, &list); dbus_message_iter_get_arg_type(&list) == DBUS_TYPE_STRUCT; dbus_message_iter_next(&list)) {
        const char *code;
        char trigger[128];
        dbus_message_iter_recurse(&list, &item);
        dbus_message_iter_get_basic(&item, &code);
        dbus_message_iter_next(&item);
        copy_value(&item, "trigger_description", trigger, sizeof(trigger));
        int added = snprintf(found + len, sizeof(found) - len, "%s %s\n", code, trigger);
        if (added < 0 || (size_t)added >= sizeof(found) - len) { found[len] = 0; break; }
        len += (size_t)added;
    }
    news = (int32_t)len;
}

// Asks for every line of `wanted`. The desktop only bothers the user with keys it does not know yet.
static void ask_for_keys(void) {
    DBusMessage *call = portal_call(SHORTCUTS, "BindShortcuts");
    const char *path = session, *parent = "";
    DBusMessageIter to, list, item, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_OBJECT_PATH, &path);
    dbus_message_iter_open_container(&to, DBUS_TYPE_ARRAY, "(sa{sv})", &list);
    char text[sizeof(wanted)], *rest = NULL;
    strcpy(text, wanted);
    for (char *line = strtok_r(text, "\n", &rest); line; line = strtok_r(NULL, "\n", &rest)) {
        char *part = NULL;
        const char *code = strtok_r(line, " ", &part), *keys = strtok_r(NULL, " ", &part);
        if (!code || !keys) continue;
        dbus_message_iter_open_container(&list, DBUS_TYPE_STRUCT, NULL, &item);
        dbus_message_iter_append_basic(&item, DBUS_TYPE_STRING, &code);
        open_options(&item, &options);
        add_text(&options, "description", part);
        add_text(&options, "preferred_trigger", keys);
        dbus_message_iter_close_container(&item, &options);
        dbus_message_iter_close_container(&list, &item);
    }
    dbus_message_iter_close_container(&to, &list);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &parent);
    open_options(&to, &options);
    add_text(&options, "handle_token", "snapfang_keys");
    dbus_message_iter_close_container(&to, &options);
    send_call(call);
}

// Asks for a session. `answer` names the response, and `name` the session.
static DBusMessage *session_call(const char *interface, const char *answer, const char *name) {
    DBusMessage *call = portal_call(interface, "CreateSession");
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    open_options(&to, &options);
    add_text(&options, "handle_token", answer);
    add_text(&options, "session_handle_token", name);
    dbus_message_iter_close_container(&to, &options);
    return call;
}

// Asks for one whole display with the pointer in the picture, and to be told a token that skips the question next time.
static void choose_source(void) {
    DBusMessage *call = portal_call(SCREENCAST, "SelectSources");
    const char *path = cast;
    dbus_uint32_t types = 1, cursor = 2, persist = 2;
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_OBJECT_PATH, &path);
    open_options(&to, &options);
    add_text(&options, "handle_token", "snapfang_source");
    add_option(&options, "types", DBUS_TYPE_UINT32, &types);
    add_option(&options, "cursor_mode", DBUS_TYPE_UINT32, &cursor);
    add_option(&options, "persist_mode", DBUS_TYPE_UINT32, &persist);
    if (old_token[0]) add_text(&options, "restore_token", old_token);
    dbus_message_iter_close_container(&to, &options);
    cast_call = send_call(call);
}

static void start_cast(void) {
    DBusMessage *call = portal_call(SCREENCAST, "Start");
    const char *path = cast, *parent = "";
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_OBJECT_PATH, &path);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &parent);
    open_options(&to, &options);
    add_text(&options, "handle_token", "snapfang_start");
    dbus_message_iter_close_container(&to, &options);
    cast_call = send_call(call);
}

// Asks for a connection that has only the shared screen. Through the usual one, a recorder that misses its screen takes
// the camera instead.
static void open_remote(void) {
    DBusMessage *call = portal_call(SCREENCAST, "OpenPipeWireRemote");
    const char *path = cast;
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_OBJECT_PATH, &path);
    open_options(&to, &options);
    dbus_message_iter_close_container(&to, &options);
    cast_call = send_call(call);
}

static bool find_pair(DBusMessageIter *all, const char *name, int32_t pair[2]) {
    DBusMessageIter value, item;
    if (!find_value(all, name, DBUS_TYPE_STRUCT, &value)) return false;
    dbus_message_iter_recurse(&value, &item);
    for (int i = 0; i < 2; i++, dbus_message_iter_next(&item)) {
        if (dbus_message_iter_get_arg_type(&item) != DBUS_TYPE_INT32) return false;
        dbus_message_iter_get_basic(&item, &pair[i]);
    }
    return true;
}

// Every Wayland desktop tells its real scales in this protocol, which libwayland does not come with.
static const struct wl_interface xdg_output;
static const struct wl_interface *const output_types[] = {&xdg_output, &wl_output_interface};
static const struct wl_interface *const no_types[2];
static const struct wl_message manager_requests[] = {{"destroy", "", (const struct wl_interface **)no_types}, {"get_xdg_output", "no", (const struct wl_interface **)output_types}};
static const struct wl_message output_requests[] = {{"destroy", "", (const struct wl_interface **)no_types}};
static const struct wl_message output_events[] = {
    {"logical_position", "ii", (const struct wl_interface **)no_types}, {"logical_size", "ii", (const struct wl_interface **)no_types},
    {"done", "", (const struct wl_interface **)no_types}, {"name", "2s", (const struct wl_interface **)no_types},
    {"description", "2s", (const struct wl_interface **)no_types},
};
static const struct wl_interface output_manager = {"zxdg_output_manager_v1", 3, 2, manager_requests, 0, NULL};
static const struct wl_interface xdg_output = {"zxdg_output_v1", 3, 1, output_requests, 5, output_events};

static void note_position(void *to, struct wl_proxy *, int32_t x, int32_t y) { struct display *it = to; it->at[0] = x, it->at[1] = y; }
static void note_size(void *to, struct wl_proxy *, int32_t w, int32_t h) { struct display *it = to; it->size[0] = w, it->size[1] = h; }
static void note_geometry(void *to, struct wl_output *, int32_t, int32_t, int32_t, int32_t, int32_t, const char *, const char *, int32_t turn) {
    ((struct display *)to)->is_turned = turn % 2;
}
static void note_mode(void *to, struct wl_output *, uint32_t flags, int32_t w, int32_t h, int32_t) {
    struct display *it = to;
    if (flags & WL_OUTPUT_MODE_CURRENT) it->pixels[0] = w, it->pixels[1] = h;
}
static void ignore_done(void *, struct wl_proxy *) {}
static void ignore_text(void *, struct wl_proxy *, const char *) {}
static void ignore_global(void *, struct wl_registry *, uint32_t) {}

static void note_global(void *manager, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    static const struct wl_output_listener listener = {.geometry = note_geometry, .mode = note_mode};
    if (strcmp(interface, output_manager.name) == 0) {
        *(struct wl_proxy **)manager = wl_registry_bind(registry, name, &output_manager, version < 3 ? version : 3);
    } else if (strcmp(interface, wl_output_interface.name) == 0 && display_count < sizeof(displays) / sizeof(displays[0])) {
        struct display *it = &displays[display_count++];
        *it = (struct display){.output = wl_registry_bind(registry, name, &wl_output_interface, 1)};
        wl_output_add_listener((struct wl_output *)it->output, &listener, it);
    }
}

// Asks on a connection of its own, which is gone right after.
static void read_displays(void) {
    static const struct wl_registry_listener listener = {note_global, ignore_global};
    static const struct { void (*position)(void *, struct wl_proxy *, int32_t, int32_t), (*size)(void *, struct wl_proxy *, int32_t, int32_t);
        void (*done)(void *, struct wl_proxy *), (*name)(void *, struct wl_proxy *, const char *), (*description)(void *, struct wl_proxy *, const char *); }
        listeners = {note_position, note_size, ignore_done, ignore_text, ignore_text};
    display_count = 0;
    struct wl_display *desktop = wl_display_connect(NULL);
    if (!desktop) return;
    struct wl_proxy *manager = NULL;
    struct wl_registry *registry = wl_display_get_registry(desktop);
    wl_registry_add_listener(registry, &listener, &manager);
    wl_display_roundtrip(desktop);
    for (size_t i = 0; manager && i < display_count; i++) {
        displays[i].details = wl_proxy_marshal_flags(manager, 1, &xdg_output, wl_proxy_get_version(manager), 0, NULL, displays[i].output);
        wl_proxy_add_listener(displays[i].details, (void (**)(void))&listeners, &displays[i]);
    }
    wl_display_roundtrip(desktop);
    // The connection does not free these.
    for (size_t i = 0; i < display_count; i++) {
        if (displays[i].details) wl_proxy_marshal_flags(displays[i].details, 0, NULL, wl_proxy_get_version(displays[i].details), WL_MARSHAL_FLAG_DESTROY);
        wl_proxy_destroy(displays[i].output);
        displays[i].details = displays[i].output = NULL;
    }
    if (manager) wl_proxy_marshal_flags(manager, 0, NULL, wl_proxy_get_version(manager), WL_MARSHAL_FLAG_DESTROY);
    wl_registry_destroy(registry);
    wl_display_disconnect(desktop);
}

// Finds where the displays begin, and returns how wide they are together.
static int32_t measure_desk(int32_t *x, int32_t *y) {
    int32_t end = INT32_MIN;
    *x = *y = INT32_MAX;
    for (size_t i = 0; i < display_count; i++) {
        struct display it = displays[i];
        if (it.size[0] <= 0) continue;
        if (it.at[0] < *x) *x = it.at[0];
        if (it.at[1] < *y) *y = it.at[1];
        if (it.at[0] + it.size[0] > end) end = it.at[0] + it.size[0];
    }
    return end > *x ? end - *x : 0;
}

int32_t snapfang_wayland_desk(int32_t *x, int32_t *y, int32_t *w) {
    read_displays();
    *w = measure_desk(x, y);
    return *w > 0;
}

// Keeps what `snapfang_portal_screen` tells about the first stream, except for the connection.
static bool take_screen(DBusMessageIter *answer) {
    DBusMessageIter streams, list, item;
    dbus_uint32_t node;
    if (!find_value(answer, "streams", DBUS_TYPE_ARRAY, &streams)) return false;
    dbus_message_iter_recurse(&streams, &list);
    if (dbus_message_iter_get_arg_type(&list) != DBUS_TYPE_STRUCT) return false;
    dbus_message_iter_recurse(&list, &item);
    dbus_message_iter_get_basic(&item, &node);
    dbus_message_iter_next(&item);
    // Plasma can also share an area, without saying where it is. Then it has no size here, and no part is on it.
    struct display shared = {0};
    int32_t at[2], from[2], width = measure_desk(&from[0], &from[1]);
    bool is_placed = find_pair(&item, "position", at);
    for (size_t i = 0; i < display_count; i++) {
        struct display it = displays[i];
        if (it.size[0] <= 0) continue;
        if (it.is_turned) it.pixels[0] = displays[i].pixels[1], it.pixels[1] = displays[i].pixels[0];
        if (is_placed && it.at[0] == at[0] && it.at[1] == at[1]) shared = it;
    }
    char token[256];
    copy_value(answer, "restore_token", token, sizeof(token));
    snprintf(screen, sizeof(screen), "%u %d %d %d %d %d %d %d %d %s", node, shared.at[0] - from[0], shared.at[1] - from[1], shared.size[0], shared.size[1],
             width, shared.pixels[0], shared.pixels[1], display_count > 1, token);
    return true;
}

static void take_response(const char *request, DBusMessageIter *from) {
    dbus_uint32_t refusal = 1;
    DBusMessageIter value;
    if (dbus_message_iter_get_arg_type(from) != DBUS_TYPE_UINT32) return;
    dbus_message_iter_get_basic(from, &refusal);
    dbus_message_iter_next(from);
    if (strcmp(request, "snapfang_session") == 0 && refusal == 0) {
        copy_value(from, "session_handle", session, sizeof(session));
        found[0] = 0;
        if (wanted[0]) ask_for_keys(); else news = 0;
    } else if (strcmp(request, "snapfang_keys") == 0) {
        if (refusal != 0) news = REFUSED;
        else if (find_value(from, "shortcuts", DBUS_TYPE_ARRAY, &value)) take_shortcuts(&value);
    } else if (strcmp(request, "snapfang_shot") == 0) {
        if (refusal == 0) copy_value(from, "uri", shot, sizeof(shot));
        is_shot_done = true;
    } else if (strcmp(request, "snapfang_folder") == 0) {
        // The user closed the question with 1. Anything above is an error.
        if (refusal == 0 && find_value(from, "uris", DBUS_TYPE_ARRAY, &value)) {
            DBusMessageIter list;
            const char *address = "";
            dbus_message_iter_recurse(&value, &list);
            if (dbus_message_iter_get_arg_type(&list) == DBUS_TYPE_STRING) dbus_message_iter_get_basic(&list, &address);
            snprintf(folder, sizeof(folder), "%s", address);
        }
        is_folder_done = refusal != 1;
    } else if (strcmp(request, "snapfang_cast") == 0 && refusal == 0) {
        copy_value(from, "session_handle", cast, sizeof(cast));
        choose_source();
    } else if (strcmp(request, "snapfang_source") == 0 && refusal == 0) {
        start_cast();
    } else if (strcmp(request, "snapfang_start") == 0 && refusal == 0 && take_screen(from)) {
        open_remote();
    } else if (strcmp(request, "snapfang_cast") == 0 || strcmp(request, "snapfang_source") == 0 || strcmp(request, "snapfang_start") == 0) {
        screen[0] = 0;
        is_screen_done = true;
    }
}

static void handle(DBusMessage *message) {
    DBusMessageIter from;
    if (dbus_message_get_type(message) == DBUS_MESSAGE_TYPE_ERROR) {
        dbus_uint32_t call = dbus_message_get_reply_serial(message);
        if (call == shot_call) is_shot_done = true;
        if (call == folder_call) is_folder_done = true;
        // Older portals cannot open the settings for this.
        if (call == change_call) news = FIXED;
        if (call == cast_call && cast[0] && old_token[0]) {
            // An old token is an error instead of a question.
            old_token[0] = 0;
            choose_source();
        } else if (call == cast_call) {
            screen[0] = 0;
            is_screen_done = true;
        }
        return;
    }
    if (dbus_message_get_type(message) == DBUS_MESSAGE_TYPE_METHOD_RETURN && dbus_message_iter_init(message, &from)) {
        dbus_uint32_t call = dbus_message_get_reply_serial(message);
        if (call == cast_call && dbus_message_iter_get_arg_type(&from) == DBUS_TYPE_UNIX_FD) {
            int own;
            dbus_message_iter_get_basic(&from, &own);
            // The recorder inherits this one, unlike what D-Bus opens.
            remote = dup(own);
            close(own);
            is_screen_done = true;
        }
        return;
    }
    if (dbus_message_get_type(message) != DBUS_MESSAGE_TYPE_SIGNAL || !dbus_message_iter_init(message, &from)) return;
    if (dbus_message_is_signal(message, "org.freedesktop.portal.Request", "Response")) {
        take_response(strrchr(dbus_message_get_path(message), '/') + 1, &from);
    } else if (dbus_message_is_signal(message, SHORTCUTS, "Activated")) {
        const char *code;
        if (!dbus_message_iter_next(&from) || dbus_message_iter_get_arg_type(&from) != DBUS_TYPE_STRING) return;
        dbus_message_iter_get_basic(&from, &code);
        pressed = atoi(code);
    } else if (dbus_message_is_signal(message, SHORTCUTS, "ShortcutsChanged")) {
        if (dbus_message_iter_next(&from) && dbus_message_iter_get_arg_type(&from) == DBUS_TYPE_ARRAY) take_shortcuts(&from);
    }
}

void snapfang_portal_ask_keys(const uint8_t *keys, size_t keys_len) {
    if (!connect_portal()) return;
    snprintf(wanted, sizeof(wanted), "%.*s", (int)keys_len, (const char *)keys);
    // A session can only ask once.
    if (session[0]) {
        send_call(dbus_message_new_method_call(PORTAL, session, "org.freedesktop.portal.Session", "Close"));
        session[0] = 0;
    }
    static unsigned count;
    char token[32];
    snprintf(token, sizeof(token), "snapfang_%u", count++);
    send_call(session_call(SHORTCUTS, "snapfang_session", token));
}

void snapfang_portal_change_keys(void) {
    if (!session[0]) return;
    DBusMessage *call = portal_call(SHORTCUTS, "ConfigureShortcuts");
    const char *path = session, *parent = "";
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_OBJECT_PATH, &path);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &parent);
    open_options(&to, &options);
    dbus_message_iter_close_container(&to, &options);
    change_call = send_call(call);
}

int32_t snapfang_portal_keys(uint8_t *into, size_t into_len) {
    int32_t now = news;
    news = UNCHANGED;
    if (now <= 0) return now;
    if ((size_t)now > into_len) return UNCHANGED;
    memcpy(into, found, (size_t)now);
    return now;
}

// Takes in what the desktop has sent.
static void read_portal(void) {
    if (!bus) return;
    if (!dbus_connection_read_write(bus, 0)) is_shot_done = is_screen_done = true;
    for (DBusMessage *message; (message = dbus_connection_pop_message(bus)); dbus_message_unref(message)) handle(message);
}

int32_t snapfang_portal_poll(void) {
    read_portal();
    int32_t code = pressed;
    pressed = -1;
    return code;
}

void snapfang_portal_ask_shot(void) {
    shot[0] = 0;
    is_shot_done = !connect_portal();
    if (is_shot_done) return;
    DBusMessage *call = portal_call("org.freedesktop.portal.Screenshot", "Screenshot");
    const char *parent = "";
    dbus_bool_t is_interactive = FALSE;
    DBusMessageIter to, options;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &parent);
    open_options(&to, &options);
    add_text(&options, "handle_token", "snapfang_shot");
    add_option(&options, "interactive", DBUS_TYPE_BOOLEAN, &is_interactive);
    dbus_message_iter_close_container(&to, &options);
    shot_call = send_call(call);
}

int32_t snapfang_portal_shot(uint8_t *into, size_t into_len) {
    if (!is_shot_done) read_portal();
    if (!is_shot_done) return -1;
    size_t len = strlen(shot);
    if (len > into_len) return 0;
    memcpy(into, shot, len);
    return (int32_t)len;
}

void snapfang_ask_folder(const uint8_t *from, size_t from_len) {
    folder[0] = 0;
    is_folder_done = !connect_portal();
    if (is_folder_done) return;
    DBusMessage *call = portal_call("org.freedesktop.portal.FileChooser", "OpenFile");
    const char *parent = "", *title = "Choose Where Screenshots and Recordings Go", *name = "current_folder";
    dbus_bool_t is_directory = TRUE;
    DBusMessageIter to, options, entry, variant, bytes;
    dbus_message_iter_init_append(call, &to);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &parent);
    dbus_message_iter_append_basic(&to, DBUS_TYPE_STRING, &title);
    open_options(&to, &options);
    add_text(&options, "handle_token", "snapfang_folder");
    add_option(&options, "directory", DBUS_TYPE_BOOLEAN, &is_directory);
    // A path is bytes here, with a zero at the end.
    dbus_message_iter_open_container(&options, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &name);
    dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "ay", &variant);
    dbus_message_iter_open_container(&variant, DBUS_TYPE_ARRAY, "y", &bytes);
    for (size_t i = 0; i <= from_len; i++) {
        uint8_t byte = i < from_len ? from[i] : 0;
        dbus_message_iter_append_basic(&bytes, DBUS_TYPE_BYTE, &byte);
    }
    dbus_message_iter_close_container(&variant, &bytes);
    dbus_message_iter_close_container(&entry, &variant);
    dbus_message_iter_close_container(&options, &entry);
    dbus_message_iter_close_container(&to, &options);
    folder_call = send_call(call);
}

int32_t snapfang_folder(uint8_t *into, size_t into_len) {
    read_portal();
    if (!is_folder_done) return -1;
    is_folder_done = false;
    size_t len = strlen(folder);
    if (len > into_len) return 0;
    memcpy(into, folder, len);
    return (int32_t)len;
}

void snapfang_portal_end_screen(void) {
    if (remote >= 0) close(remote);
    remote = -1;
    if (cast[0]) send_call(dbus_message_new_method_call(PORTAL, cast, "org.freedesktop.portal.Session", "Close"));
    cast[0] = screen[0] = 0;
}

void snapfang_portal_ask_screen(const uint8_t *token, size_t token_len) {
    snapfang_portal_end_screen();
    is_screen_done = !connect_portal();
    if (is_screen_done) return;
    snprintf(old_token, sizeof(old_token), "%.*s", (int)token_len, (const char *)token);
    read_displays();
    static unsigned count;
    char name[32];
    snprintf(name, sizeof(name), "snapfang_cast_%u", count++);
    cast_call = send_call(session_call(SCREENCAST, "snapfang_cast", name));
}

int32_t snapfang_portal_screen(uint8_t *into, size_t into_len) {
    if (!is_screen_done) read_portal();
    if (!is_screen_done) return -1;
    if (remote < 0 || !screen[0]) return 0;
    int len = snprintf((char *)into, into_len, "%d %s", remote, screen);
    return len < 0 || (size_t)len >= into_len ? 0 : len;
}
