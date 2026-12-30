// The system tray, and the one running Snapfang that owns it. Blood has neither.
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
// The number FFmpeg gives the display at a point on Windows, or -1.
int32_t snapfang_output_at(int32_t x, int32_t y);

#define TRAY_ICON_SIZE 32

// One pixel of the icon as 0xAARRGGBB: a red dot while recording, and otherwise the corners of a frame.
// macOS has symbols of its own for both.
static inline uint32_t tray_pixel(int x, int y, int32_t is_recording) {
    int dx = x < 16 ? 15 - x : x - 16, dy = y < 16 ? 15 - y : y - 16;
    if (is_recording) return dx * dx + dy * dy <= 144 ? 0xffff3b30u : 0u;
    int is_edge = (dx >= 10 && dx <= 13 && dy <= 13) || (dy >= 10 && dy <= 13 && dx <= 13);
    return is_edge && dx >= 5 && dy >= 5 ? 0xff0a84ffu : 0u;
}
