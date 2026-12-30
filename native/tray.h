// The system tray, the one running Snapfang that owns it, screenshots, and the Trash. Blood has none of them.
// src/tray.blood declares these functions and decides what the codes mean.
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
// points from the top left of the main one, and can leave out Snapfang's own windows. Windows takes the display of the
// pointer. Returns 1 with the size in pixels, 0 when the system's tool has to do it, and -1 when the capture failed.
int32_t snapfang_capture_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self, int32_t *out_w, int32_t *out_h);
// Writes the kept picture to `rgba` and forgets it, even when it does not fit. Returns 0 when nothing was written.
int32_t snapfang_capture_copy(uint8_t *rgba, size_t rgba_len);
// Keeps a picture made with `malloc` for `snapfang_capture_copy`. Only for the other file of Windows.
void snapfang_capture_keep(uint8_t *rgba, size_t rgba_len);
// Moves a file to the Trash of macOS or the Recycle Bin of Windows. Returns 0 when it stays where it is.
int32_t snapfang_trash(const uint8_t *path, size_t path_len);
// Puts a PNG on the clipboard of macOS or Windows. Returns 0 when that fails.
int32_t snapfang_copy_png(const uint8_t *png, size_t png_len);
// Lets text reach the terminal that started the app. Windows cuts apps with a window off from it.
void snapfang_open_terminal(void);
// Takes the screenshot keys of the system until the app quits, or gives them back when `keys` is empty.
// macOS only stops answering its own. Windows has to be asked for each press: every line of `keys` is the code to poll,
// the key, and the modifiers, which are Ctrl 1, Shift 2, Alt 4, and Win 8.
void snapfang_take_keys(const uint8_t *keys, size_t keys_len);
// Whether Linux runs on X11 and has Xlib, so that keys can work from any app. Other systems have keys of Blood.
int32_t snapfang_has_x11_keys(void);
// Takes these keys on X11 until the app quits, in place of those from the last call. Every line of `keys` is the code to
// poll, the KeySym, and the modifiers, which are the same as above. Returns a bit for each line, from the lowest up,
// that is set unless another app has the key.
uint32_t snapfang_bind_x11_keys(const uint8_t *keys, size_t keys_len);
// Whether Snapfang may scroll other apps. macOS needs the Accessibility permission for that. Linux uses a tool.
int32_t snapfang_can_scroll(void);
// Scrolls down what is at a place of the desktop, and leaves the pointer where it is. macOS counts in points from the top
// left of the main display, and Windows in pixels. A notch is about 100 points. Returns 0 when that is not possible.
int32_t snapfang_scroll_down(int32_t x, int32_t y, int32_t notches);
// Starts to record an area of the desktop of Windows, in pixels, to an MP4. An empty area is the display of the pointer.
// Other systems use a tool.
void snapfang_record_start(const uint8_t *path, size_t path_len, int32_t x, int32_t y, int32_t w, int32_t h);
// Starts to write what a video of Windows shows from one second to another to a new MP4. Other systems use a tool.
void snapfang_trim_start(const uint8_t *path, size_t path_len, const uint8_t *to_path, size_t to_path_len, double from, double to);
// Whether the recording or trim that was started last still runs.
int32_t snapfang_job_is_running(void);
// Stops it and waits until its file is finished. Returns 0 when that is a whole video, and otherwise an error of Windows.
int32_t snapfang_job_stop(void);
// Keeps the frame that a video of Windows shows at a second for `snapfang_capture_copy`, at most 1600 wide.
// Returns 1 with its size in pixels and the length of the video, and 0 when it cannot be read. Other systems use a tool.
int32_t snapfang_video_peek(const uint8_t *path, size_t path_len, double at, int32_t *w, int32_t *h, double *seconds);
// Plays a video of macOS or Windows from one second to another, without showing it. Linux uses FFmpeg.
void snapfang_video_open(const uint8_t *path, size_t path_len, double from, double to, int32_t w, int32_t h);
// Writes how far the video is to `at`, and the frame of that moment to `rgba` when there is a new one.
// Returns 1 for a new frame, 0 for none, -1 at the end, and -2 when the video cannot be played.
int32_t snapfang_video_frame(uint8_t *rgba, size_t rgba_len, double *at);
void snapfang_video_close(void);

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
