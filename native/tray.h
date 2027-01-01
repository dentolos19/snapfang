// The system tray, the one running Snapfang that owns it, screenshots, and the Trash. Blood has none of them.
// src/platform/tray.blood declares these functions and decides what the codes mean.
#pragma once
#include <stddef.h>
#include <stdint.h>

// Hands `code` to a Snapfang that already runs. Returns 1 when there is one, and it then polls the code.
int32_t snapfang_tray_send(int32_t code);
// Claims to be the running Snapfang and adds the icon. Needs a window to have been opened first.
void snapfang_tray_open(void);
// Whether the user has a tray that shows the icon.
int32_t snapfang_tray_is_shown(void);
// Each line of `menu` is a code, a space, and a label, or "-" for a separator. `title` says how a recording goes.
void snapfang_tray_set(const uint8_t *menu, size_t menu_len, const uint8_t *title, size_t title_len, int32_t is_recording);
// The code that was chosen or sent since the last call, or -1.
int32_t snapfang_tray_poll(void);
// How high the main display of macOS is in points, or 0 when that is unknown.
float snapfang_main_display_height(void);
// Captures a whole display and keeps the picture for `snapfang_capture_copy`. macOS takes the display at the area, in
// points from the top left of the main one, and can leave out Snapfang's own windows. Returns 1 with the size in pixels,
// 0 when the system's tool has to do it, and -1 when the capture failed.
int32_t snapfang_capture_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self, int32_t *out_w, int32_t *out_h);
// Like `snapfang_capture_take`, but only a part of the display, in pixels of its picture, which then is exactly that large.
// Finds the display only the first time, so `snapfang_capture_scroll_end` has to follow the last one.
int32_t snapfang_capture_scroll_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self,
                                     int32_t part_x, int32_t part_y, int32_t part_w, int32_t part_h);
void snapfang_capture_scroll_end(void);
// Where the displays of Wayland begin, and how wide they are together, in points. Returns 0 when that is unknown.
int32_t snapfang_wayland_desk(int32_t *x, int32_t *y, int32_t *w);
// Writes the kept picture to `rgba` and forgets it, even when it does not fit. Returns 0 when nothing was written.
int32_t snapfang_capture_copy(uint8_t *rgba, size_t rgba_len);
// Moves a file to the Trash of macOS. Returns 0 when it stays where it is.
int32_t snapfang_trash(const uint8_t *path, size_t path_len);
// Asks the user for a folder, starting in `from`. macOS waits for the answer, and Linux asks the desktop portal.
void snapfang_ask_folder(const uint8_t *from, size_t from_len);
// Writes the address of the folder that was chosen since the last call to `into` and returns how long that is, 0 when the
// desktop could not ask, and -1 when nothing was chosen.
int32_t snapfang_folder(uint8_t *into, size_t into_len);
// Puts a PNG on the clipboard of macOS. Returns 0 when that fails.
int32_t snapfang_copy_png(const uint8_t *png, size_t png_len);
// Stops macOS from answering its own screenshot keys until the app quits, or lets it answer them again.
void snapfang_take_keys(int32_t is_on);
// Whether Linux runs on X11 and has Xlib, so that keys can work from any app. Other systems have keys of Blood.
int32_t snapfang_has_x11_keys(void);
// Takes these keys on X11 until the app quits, in place of those from the last call. Every line of `keys` is the code to
// poll, the KeySym, and the modifiers, which are Ctrl 1, Shift 2, Alt 4, and Win 8. Returns a bit for each line,
// from the lowest up, that is set unless another app has the key.
uint32_t snapfang_bind_x11_keys(const uint8_t *keys, size_t keys_len);
// Asks the desktop of Linux for keys on Wayland, or only whether it has any when `keys` is empty. Every line of `keys` is
// the code to poll, the keys to suggest, and what they do. The desktop shows them to the user, who can change them.
void snapfang_portal_ask_keys(const uint8_t *keys, size_t keys_len);
// Opens the settings of the desktop for the keys it gave.
void snapfang_portal_change_keys(void);
// Writes the keys that the desktop gave to `into` when they changed, and returns how long that is. Every line is a code and
// what the desktop calls its key. Returns 0 when it only could give some, -1 when nothing changed, -2 when the user refused,
// and -3 when it cannot open its settings.
int32_t snapfang_portal_keys(uint8_t *into, size_t into_len);
// The code of a key that the desktop gave and that was pressed, or -1. `snapfang_tray_poll` asks for it.
int32_t snapfang_portal_poll(void);
// Asks the desktop of Linux for a screenshot. GNOME asks the user the first time, but only while the app has the focus.
void snapfang_portal_ask_shot(void);
// Writes the address of the file that was asked for to `into` and returns how long that is, 0 when the desktop refused,
// and -1 while there is no answer.
int32_t snapfang_portal_shot(uint8_t *into, size_t into_len);
// Asks the desktop of Linux to share one screen, and ends the last one. The user chooses it, unless `token` is from an earlier answer.
void snapfang_portal_ask_screen(const uint8_t *token, size_t token_len);
// Writes the answer to `into` and returns how long that is, 0 when nothing was shared, and -1 while there is no answer. It
// has the file descriptor of a PipeWire connection, the node there, the place and size of the screen among all of them
// and their width together, in points, its own size in pixels, whether there are other screens, and the next token, if any, with spaces between them.
int32_t snapfang_portal_screen(uint8_t *into, size_t into_len);
void snapfang_portal_end_screen(void);
// Whether the main window has to draw its own title bar, which only some desktops of Wayland leave to it: 0 when not,
// 1 when it does, and 2 when it is maximized as well.
int32_t snapfang_frame_state(void);
// Does what a title bar does: 0 moves the window with the pointer that is held down, 1 opens the menu of the desktop at a
// place in the window, 2 minimizes, 3 maximizes or restores, and 4 closes. `FRAME_EDGE` and more resizes, with top 1,
// bottom 2, left 4, and right 8 added to it. Only for a window that is open.
void snapfang_frame_act(int32_t act, int32_t x, int32_t y);
#define FRAME_EDGE 16
// Whether Snapfang may scroll other apps. macOS needs the Accessibility permission for that. Linux uses a tool.
int32_t snapfang_can_scroll(void);
// Scrolls down what is at a place of the desktop, and leaves the pointer where it is. macOS counts in points from the top
// left of the main display. A notch is about 100 points. Returns 0 when that is not possible.
int32_t snapfang_scroll_down(int32_t x, int32_t y, int32_t notches);
// Plays a video of macOS from one second to another, without showing it. Linux uses FFmpeg.
void snapfang_video_open(const uint8_t *path, size_t path_len, double from, double to, int32_t w, int32_t h);
// Writes how far the video is to `at`, and the frame of that moment to `rgba` when there is a new one.
// Returns 1 for a new frame, 0 for none, -1 at the end, and -2 when the video cannot be played.
int32_t snapfang_video_frame(uint8_t *rgba, size_t rgba_len, double *at);
void snapfang_video_close(void);
// Keeps the frame of a video of macOS at a second for `snapfang_video_peek_copy`, no side longer than `max_side`. Also tells its
// size, how long the video runs, and whether H.264 cannot keep it at 60 frames per second. Returns 0 when a tool has to do it.
// The video stays open for the next frame until `snapfang_video_peek_end`.
int32_t snapfang_video_peek_take(const uint8_t *path, size_t path_len, double at, int32_t max_side,
                                 int32_t *out_w, int32_t *out_h, double *out_seconds, int32_t *out_is_large);
// Writes the kept frame to `rgba` and forgets it, even when it does not fit. Returns 0 when nothing was written.
int32_t snapfang_video_peek_copy(uint8_t *rgba, size_t rgba_len);
void snapfang_video_peek_end(void);

#define TRAY_ICON_SIZE 32

// Whether the logo covers a point. The numbers are those of icon.svg, which is 512 wide.
static inline bool logo_covers(float x, float y) {
    if (x > 256) x = 512 - x;
    // The outside of each corner is round.
    float dx = x < 140 ? x - 140 : 0, dy = y < 140 ? y - 140 : y > 372 ? y - 372 : 0;
    if (dx * dx + dy * dy > 60 * 60) return false;
    if (y < 128 || y > 384) {
        dx = x - 200, dy = y - (y < 128 ? 104 : 408);
        return x <= 200 || dx * dx + dy * dy <= 24 * 24;
    }
    if (y <= 288) {
        float left = y > 140 ? (y - 140) / 148 : 0, right = y > 144 ? (y - 144) / 144 : 0;
        return x >= 80 + 44 * left * left && x <= 172 - 48 * right * right;
    }
    dx = x - 104, dy = y - 336;
    return x <= 128 && (y >= 336 || dx * dx + dy * dy <= 24 * 24);
}

// One pixel of the icon as 0xAARRGGBB with smooth edges: a red dot while recording, and otherwise the logo in orange.
// macOS uses only how opaque it is, and has a symbol of its own for recording.
static inline uint32_t tray_pixel(int x, int y, int32_t is_recording) {
    int covered = 0;
    for (int i = 0; i < 16; i++) {
        float dx = (float)x + (float)(i % 4) / 4 + 0.125f - 16, dy = (float)y + (float)(i / 4) / 4 + 0.125f - 16;
        // The logo is 352 wide and leaves one pixel free on each side.
        covered += is_recording ? dx * dx + dy * dy <= 144 : logo_covers(256 + dx * 352 / 30, 256 + dy * 352 / 30);
    }
    return (uint32_t)(covered * 255 / 16) << 24 | (is_recording ? 0xff3b30u : 0xf06424u);
}
