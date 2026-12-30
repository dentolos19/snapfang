// Keys that work from any app on Wayland, and screenshots and recordings on GNOME. Apps have to ask the desktop portal.
// It answers with signals.
#define _GNU_SOURCE
#include "tray.h"
#include <dbus/dbus.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PORTAL "org.freedesktop.portal.Desktop"
#define PORTAL_PATH "/org/freedesktop/portal/desktop"
#define SHORTCUTS "org.freedesktop.portal.GlobalShortcuts"
#define SCREENCAST "org.freedesktop.portal.ScreenCast"
#define DISPLAYS "org.gnome.Mutter.DisplayConfig"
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

// The displays as GNOME arranges them. Scales are 1 where it arranges them in pixels.
static struct { int32_t x, y; double scale; } displays[16];
static size_t display_count;
static dbus_uint32_t displays_call, cast_call;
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

static void ask_for_cast(void) {
    static unsigned count;
    char name[32];
    snprintf(name, sizeof(name), "snapfang_cast_%u", count++);
    cast_call = send_call(session_call(SCREENCAST, "snapfang_cast", name));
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

// Keeps what `snapfang_portal_screen` tells about the first stream, except for the connection.
static bool take_screen(DBusMessageIter *answer) {
    DBusMessageIter streams, list, item;
    dbus_uint32_t node;
    int32_t at[2], size[2];
    if (!find_value(answer, "streams", DBUS_TYPE_ARRAY, &streams)) return false;
    dbus_message_iter_recurse(&streams, &list);
    if (dbus_message_iter_get_arg_type(&list) != DBUS_TYPE_STRUCT) return false;
    dbus_message_iter_recurse(&list, &item);
    dbus_message_iter_get_basic(&item, &node);
    dbus_message_iter_next(&item);
    if (!find_pair(&item, "position", at) || !find_pair(&item, "size", size)) return false;
    // GNOME draws a screenshot of all displays at the largest of their scales.
    double own = 1, largest = 0;
    for (size_t i = 0; i < display_count; i++) {
        if (displays[i].x == at[0] && displays[i].y == at[1]) own = displays[i].scale;
        if (displays[i].scale > largest) largest = displays[i].scale;
    }
    if (largest == 0) largest = 1;
    char token[256];
    copy_value(answer, "restore_token", token, sizeof(token));
    snprintf(screen, sizeof(screen), "%u %d %d %d %d %d %d %d %s", node, (int)(at[0] * largest + 0.5), (int)(at[1] * largest + 0.5),
             (int)(size[0] * largest + 0.5), (int)(size[1] * largest + 0.5), (int)(size[0] * own + 0.5), (int)(size[1] * own + 0.5),
             display_count > 1, token);
    return true;
}

static void take_displays(DBusMessageIter *from) {
    DBusMessageIter list, item;
    dbus_uint32_t layout = 1;
    display_count = 0;
    // A number and the monitors come before the displays, and the properties after them.
    if (!dbus_message_iter_next(from) || !dbus_message_iter_next(from) || dbus_message_iter_get_arg_type(from) != DBUS_TYPE_ARRAY) return;
    for (dbus_message_iter_recurse(from, &list); dbus_message_iter_get_arg_type(&list) == DBUS_TYPE_STRUCT; dbus_message_iter_next(&list)) {
        if (display_count == sizeof(displays) / sizeof(displays[0])) break;
        dbus_message_iter_recurse(&list, &item);
        dbus_message_iter_get_basic(&item, &displays[display_count].x);
        dbus_message_iter_next(&item);
        dbus_message_iter_get_basic(&item, &displays[display_count].y);
        dbus_message_iter_next(&item);
        dbus_message_iter_get_basic(&item, &displays[display_count++].scale);
    }
    DBusMessageIter value;
    if (dbus_message_iter_next(from) && find_value(from, "layout-mode", DBUS_TYPE_UINT32, &value)) dbus_message_iter_get_basic(&value, &layout);
    if (layout == 2) for (size_t i = 0; i < display_count; i++) displays[i].scale = 1;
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
        // Older portals cannot open the settings for this.
        if (call == change_call) news = FIXED;
        if (call == displays_call) ask_for_cast();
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
        if (call == displays_call) {
            take_displays(&from);
            ask_for_cast();
        } else if (call == cast_call && dbus_message_iter_get_arg_type(&from) == DBUS_TYPE_UNIX_FD) {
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
    displays_call = send_call(dbus_message_new_method_call(DISPLAYS, "/org/gnome/Mutter/DisplayConfig", DISPLAYS, "GetCurrentState"));
}

int32_t snapfang_portal_screen(uint8_t *into, size_t into_len) {
    if (!is_screen_done) read_portal();
    if (!is_screen_done) return -1;
    if (remote < 0 || !screen[0]) return 0;
    int len = snprintf((char *)into, into_len, "%d %s", remote, screen);
    return len < 0 || (size_t)len >= into_len ? 0 : len;
}
