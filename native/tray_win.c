#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "tray.h"

#define CLASS_NAME L"SnapfangTray"
#define ICON_EVENT (WM_APP + 1)
#define SENT_CODE (WM_APP + 2)
#define MENU_SIZE 512

static int32_t chosen = -1;
static HWND window;
static UINT taskbar_created;
static bool is_shown;
static NOTIFYICONDATAW icon = {.cbSize = sizeof(icon), .uID = 1, .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP};
static wchar_t menu_lines[MENU_SIZE];

static HICON draw_icon(int32_t is_recording) {
    uint32_t pixels[TRAY_ICON_SIZE * TRAY_ICON_SIZE];
    uint8_t mask[TRAY_ICON_SIZE * TRAY_ICON_SIZE / 8] = {0};
    for (int i = 0; i < TRAY_ICON_SIZE * TRAY_ICON_SIZE; i++) {
        pixels[i] = tray_pixel(i % TRAY_ICON_SIZE, i / TRAY_ICON_SIZE, is_recording);
    }
    ICONINFO info = {
        .fIcon = TRUE,
        .hbmMask = CreateBitmap(TRAY_ICON_SIZE, TRAY_ICON_SIZE, 1, 1, mask),
        .hbmColor = CreateBitmap(TRAY_ICON_SIZE, TRAY_ICON_SIZE, 1, 32, pixels),
    };
    HICON result = CreateIconIndirect(&info);
    DeleteObject(info.hbmMask);
    DeleteObject(info.hbmColor);
    return result;
}

static void open_menu(void) {
    HMENU menu = CreatePopupMenu();
    wchar_t lines[MENU_SIZE], *next = NULL;
    wcscpy(lines, menu_lines);
    for (wchar_t *line = wcstok_s(lines, L"\n", &next); line; line = wcstok_s(NULL, L"\n", &next)) {
        wchar_t *label;
        long code = wcstol(line, &label, 10);
        // One more than the code, because 0 means that nothing was chosen.
        if (label == line) AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        else AppendMenuW(menu, MF_STRING, (UINT_PTR)code + 1, label + 1);
    }
    POINT at;
    GetCursorPos(&at);
    // Without both of these the menu stays open when the user clicks somewhere else.
    SetForegroundWindow(window);
    BOOL id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, at.x, at.y, 0, window, NULL);
    PostMessageW(window, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (id > 0) chosen = id - 1;
}

static LRESULT CALLBACK handle(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    if (message == ICON_EVENT) {
        if (l == WM_LBUTTONUP || l == WM_RBUTTONUP) open_menu();
        return 0;
    }
    if (message == SENT_CODE) {
        chosen = (int32_t)w;
        return 0;
    }
    // Explorer started again and forgot every icon.
    if (message == taskbar_created && icon.hIcon) is_shown = Shell_NotifyIconW(NIM_ADD, &icon);
    return DefWindowProcW(hwnd, message, w, l);
}

static void remove_icon(void) {
    Shell_NotifyIconW(NIM_DELETE, &icon);
}

int32_t snapfang_tray_send(int32_t code) {
    HWND other = FindWindowW(CLASS_NAME, NULL);
    if (!other) return 0;
    DWORD process = 0;
    GetWindowThreadProcessId(other, &process);
    // Lets the running Snapfang come to the front.
    AllowSetForegroundWindow(process);
    return PostMessageW(other, SENT_CODE, (WPARAM)code, 0) != 0;
}

void snapfang_tray_open(void) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSW class = {.lpfnWndProc = handle, .hInstance = instance, .lpszClassName = CLASS_NAME};
    RegisterClassW(&class);
    taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    window = CreateWindowExW(WS_EX_TOOLWINDOW, CLASS_NAME, L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, instance, NULL);
    icon.hWnd = window;
    icon.uCallbackMessage = ICON_EVENT;
    atexit(remove_icon);
}

int32_t snapfang_tray_is_shown(void) {
    return is_shown;
}

static void widen(const uint8_t *bytes, size_t len, wchar_t *out, int size) {
    int count = len ? MultiByteToWideChar(CP_UTF8, 0, (const char *)bytes, (int)len, out, size - 1) : 0;
    out[count] = 0;
}

void snapfang_tray_set(const uint8_t *menu, size_t menu_len, const uint8_t *title, size_t title_len, int32_t is_recording) {
    HICON old = icon.hIcon;
    wchar_t time[32];
    widen(menu, menu_len, menu_lines, MENU_SIZE);
    widen(title, title_len, time, 32);
    wcscpy(icon.szTip, L"Snapfang");
    if (is_recording) {
        wcscat(icon.szTip, L" is recording: ");
        wcscat(icon.szTip, time);
    }
    icon.hIcon = draw_icon(is_recording);
    is_shown = Shell_NotifyIconW(is_shown ? NIM_MODIFY : NIM_ADD, &icon);
    if (old) DestroyIcon(old);
}

int32_t snapfang_tray_poll(void) {
    int32_t code = chosen;
    chosen = -1;
    return code;
}

float snapfang_main_display_height(void) { return 0.0f; }

static uint8_t *captured_rgba;
static size_t captured_len;

static void forget_capture(void) {
    free(captured_rgba);
    captured_rgba = NULL, captured_len = 0;
}

// Reads an area of the desktop, in pixels, as opaque RGBA.
static uint8_t *read_desktop(RECT area) {
    int w = area.right - area.left, h = area.bottom - area.top;
    if (w <= 0 || h <= 0) return NULL;
    size_t count = (size_t)w * (size_t)h;
    uint32_t *pixels = malloc(count * 4);
    HDC desktop = GetDC(NULL);
    HDC canvas = desktop ? CreateCompatibleDC(desktop) : NULL;
    HBITMAP bitmap = desktop ? CreateCompatibleBitmap(desktop, w, h) : NULL;
    bool is_read = false;
    if (pixels && canvas && bitmap) {
        HGDIOBJ old = SelectObject(canvas, bitmap);
        is_read = old && BitBlt(canvas, 0, 0, w, h, desktop, area.left, area.top, SRCCOPY | CAPTUREBLT);
        // GetDIBits refuses a bitmap that is still selected.
        if (old) SelectObject(canvas, old);
        // A negative height puts the top row first.
        BITMAPINFO about = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = w, .biHeight = -h, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
        is_read = is_read && GetDIBits(canvas, bitmap, 0, (UINT)h, pixels, &about, DIB_RGB_COLORS) == h;
    }
    if (bitmap) DeleteObject(bitmap);
    if (canvas) DeleteDC(canvas);
    if (desktop) ReleaseDC(NULL, desktop);
    if (!is_read) {
        free(pixels);
        return NULL;
    }
    // Swaps blue and red, and leaves nothing see-through.
    for (size_t i = 0; i < count; i++) pixels[i] = 0xff000000u | (pixels[i] & 0xff00u) | (pixels[i] & 0xffu) << 16 | (pixels[i] >> 16 & 0xffu);
    return (uint8_t *)pixels;
}

void snapfang_capture_keep(uint8_t *rgba, size_t rgba_len) {
    forget_capture();
    captured_rgba = rgba, captured_len = rgba_len;
}

// Makes Windows count in real pixels on this thread, and returns what to set again afterwards.
static HANDLE set_awareness(HANDLE to) {
    typedef HANDLE(WINAPI *SetAwareness)(HANDLE);
    // Older ones do not have the function.
    SetAwareness set = (SetAwareness)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext");
    return set && to ? set(to) : NULL;
}

// Per monitor, version 2.
#define REAL_PIXELS ((HANDLE)(INT_PTR)-4)

int32_t snapfang_capture_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self, int32_t *out_w, int32_t *out_h) {
    (void)x, (void)y, (void)w, (void)h, (void)exclude_self;
    forget_capture();
    // Without this Windows hands back a scaled picture.
    HANDLE old = set_awareness(REAL_PIXELS);
    POINT at;
    MONITORINFO info = {.cbSize = sizeof(info)};
    if (GetCursorPos(&at) && GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &info)) captured_rgba = read_desktop(info.rcMonitor);
    set_awareness(old);
    if (!captured_rgba) return 0;
    *out_w = info.rcMonitor.right - info.rcMonitor.left;
    *out_h = info.rcMonitor.bottom - info.rcMonitor.top;
    captured_len = (size_t)*out_w * (size_t)*out_h * 4;
    return 1;
}

int32_t snapfang_capture_copy(uint8_t *rgba, size_t rgba_len) {
    bool fits = captured_rgba && rgba && rgba_len == captured_len;
    if (fits) memcpy(rgba, captured_rgba, rgba_len);
    forget_capture();
    return fits;
}

int32_t snapfang_trash(const uint8_t *path, size_t path_len) {
    // The shell reads a list of paths that ends in an empty one, and takes only backslashes.
    wchar_t files[MAX_PATH + 1] = {0};
    widen(path, path_len, files, MAX_PATH);
    if (!files[0]) return 0;
    for (wchar_t *at = files; *at; at++) if (*at == L'/') *at = L'\\';
    SHFILEOPSTRUCTW work = {
        .wFunc = FO_DELETE,
        .pFrom = files,
        // Asks first where there is no Recycle Bin and the file would be gone for good.
        .fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_SILENT | FOF_NOERRORUI,
    };
    return SHFileOperationW(&work) == 0 && !work.fAnyOperationsAborted;
}

int32_t snapfang_copy_png(const uint8_t *png, size_t png_len) {
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, png_len);
    void *copy = memory ? GlobalLock(memory) : NULL;
    // Windows only takes data from a clipboard that belongs to a window.
    HWND owner = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    bool is_copied = false;
    if (copy) {
        memcpy(copy, png, png_len);
        GlobalUnlock(memory);
        if (owner && OpenClipboard(owner)) {
            is_copied = EmptyClipboard() && SetClipboardData(RegisterClipboardFormatW(L"PNG"), memory);
            CloseClipboard();
        }
    }
    // The clipboard owns the memory once it has it.
    if (memory && !is_copied) GlobalFree(memory);
    if (owner) DestroyWindow(owner);
    return is_copied;
}

void snapfang_open_terminal(void) {
    // A pipe or a file already gets the text.
    if (GetStdHandle(STD_OUTPUT_HANDLE) || !AttachConsole(ATTACH_PARENT_PROCESS)) return;
    HANDLE screen = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (screen != INVALID_HANDLE_VALUE) SetStdHandle(STD_OUTPUT_HANDLE, screen);
}

static struct {
    int code, key, mods;
} taken[8];
static int taken_count;
static HANDLE hook_thread;
static DWORD hook_thread_id;

static bool is_held(int key) {
    return GetAsyncKeyState(key) < 0;
}

static LRESULT CALLBACK on_key(int action, WPARAM w, LPARAM l) {
    static int down;
    const KBDLLHOOKSTRUCT *event = (const KBDLLHOOKSTRUCT *)l;
    int key = (int)event->vkCode;
    if (action != HC_ACTION) return CallNextHookEx(NULL, action, w, l);
    // Other apps see neither the repeats nor the release of a key whose press they missed.
    if (key == down) {
        if (event->flags & LLKHF_UP) down = 0;
        return 1;
    }
    if (event->flags & LLKHF_UP) return CallNextHookEx(NULL, action, w, l);
    int mods = is_held(VK_CONTROL) | is_held(VK_SHIFT) << 1 | is_held(VK_MENU) << 2 | (is_held(VK_LWIN) || is_held(VK_RWIN)) << 3;
    for (int i = 0; i < taken_count; i++) {
        if (taken[i].key != key || taken[i].mods != mods) continue;
        down = key;
        // A key that means nothing keeps the Start menu closed when Win is let go,
        // and lets Snapfang come to the front, which only the app with the last input may.
        INPUT nothing[2] = {{.type = INPUT_KEYBOARD, .ki.wVk = 0xE8}, {.type = INPUT_KEYBOARD, .ki = {.wVk = 0xE8, .dwFlags = KEYEVENTF_KEYUP}}};
        SendInput(2, nothing, sizeof(INPUT));
        PostMessageW(window, SENT_CODE, (WPARAM)taken[i].code, 0);
        return 1;
    }
    return CallNextHookEx(NULL, action, w, l);
}

// Windows waits for this at every key press, so it cannot share a thread with captures.
static DWORD WINAPI watch_keys(void *ready) {
    MSG message;
    HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, on_key, GetModuleHandleW(NULL), 0);
    // Also creates the queue that WM_QUIT is sent to.
    PeekMessageW(&message, NULL, 0, 0, PM_NOREMOVE);
    SetEvent(ready);
    while (GetMessageW(&message, NULL, 0, 0) > 0) {}
    if (hook) UnhookWindowsHookEx(hook);
    return 0;
}

void snapfang_take_keys(const uint8_t *keys, size_t keys_len) {
    if (hook_thread) {
        PostThreadMessageW(hook_thread_id, WM_QUIT, 0, 0);
        WaitForSingleObject(hook_thread, INFINITE);
        CloseHandle(hook_thread);
        hook_thread = NULL;
    }
    char text[256] = {0}, *next = text;
    memcpy(text, keys, keys_len < sizeof(text) ? keys_len : sizeof(text) - 1);
    for (taken_count = 0; taken_count < 8 && *next; taken_count++) {
        taken[taken_count].code = (int)strtol(next, &next, 10);
        taken[taken_count].key = (int)strtol(next, &next, 10);
        taken[taken_count].mods = (int)strtol(next, &next, 10);
        if (*next) next++;
    }
    if (!taken_count) return;
    HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    hook_thread = CreateThread(NULL, 0, watch_keys, ready, 0, &hook_thread_id);
    if (hook_thread) WaitForSingleObject(ready, INFINITE);
    CloseHandle(ready);
}

// Blood registers keys here. Only Linux needs these.
int32_t snapfang_has_x11_keys(void) { return 0; }

uint32_t snapfang_bind_x11_keys(const uint8_t *keys, size_t keys_len) {
    (void)keys, (void)keys_len;
    return 0;
}

int32_t snapfang_can_scroll(void) { return 1; }

// A move of the pointer to a pixel of the desktop. Windows takes 65536 steps for the whole width and height, and the
// middle of a pixel is sure to lead back to it.
static INPUT move_to(LONG x, LONG y) {
    int64_t left = GetSystemMetrics(SM_XVIRTUALSCREEN), top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int64_t w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    return (INPUT){.type = INPUT_MOUSE, .mi = {
        .dx = w > 0 ? (LONG)(((x - left) * 65536 + 32768) / w) : 0,
        .dy = h > 0 ? (LONG)(((y - top) * 65536 + 32768) / h) : 0,
        .dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK,
    }};
}

// The wheel turns what is under the pointer. Going there and back in one batch, so that the user can still reach the
// controls, is adapted from SpatterShot, https://github.com/ahmethacibalgil/spattershot, MIT License,
// Copyright (c) 2026 Ahmet Faruk Hacıbalgil.
int32_t snapfang_scroll_down(int32_t x, int32_t y, int32_t notches) {
    HANDLE old = set_awareness(REAL_PIXELS);
    POINT back;
    bool is_sent = false;
    if (GetCursorPos(&back)) {
        INPUT turn = {.type = INPUT_MOUSE, .mi = {.mouseData = (DWORD)(-notches * WHEEL_DELTA), .dwFlags = MOUSEEVENTF_WHEEL}};
        INPUT all[3] = {move_to(x, y), turn, move_to(back.x, back.y)};
        is_sent = SendInput(3, all, sizeof(INPUT)) == 3;
    }
    set_awareness(old);
    return is_sent;
}
