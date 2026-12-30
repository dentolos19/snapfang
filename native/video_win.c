// Records, reads, plays, and trims videos with Media Foundation. Its N editions and servers do without it.
// Everything runs on one thread beside the window, and there is only ever one such job.
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#include <stdlib.h>
#include <string.h>
#include "tray.h"

// Media Foundation counts in units of 100 ns.
#define SECOND 10000000LL
#define FRAME_RATE 60
#define FRAME (SECOND / FRAME_RATE)
#define PATH_SIZE 1024
#define PEEK_WIDTH 1600
// The encoder of Windows refuses anything smaller.
#define MIN_SIZE 48
#define FIRST_VIDEO ((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM)
// Older headers do not have it.
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

// Goes on only while everything has worked.
#define THEN(call) do { if (SUCCEEDED(hr)) hr = (call); } while (0)

// The library that has those of codecapi.h would only be linked for these.
static const GUID RATE_CONTROL = {0x1c0608e9, 0x370c, 0x4710, {0x8a, 0x58, 0xcb, 0x61, 0x81, 0xc4, 0x24, 0x23}};
static const GUID QUALITY = {0xfcbf57a3, 0x7ea5, 0x4b0c, {0x96, 0x44, 0x69, 0xb4, 0x0c, 0x39, 0xc3, 0x91}};
static const GUID KEY_FRAMES = {0x95f31b26, 0x95a4, 0x41aa, {0x93, 0x03, 0x24, 0x6a, 0x7f, 0xc6, 0xee, 0xf1}};

static struct {
    HANDLE thread, stop, timer;
    HRESULT (*work)(void);
    HRESULT result;
    wchar_t path[PATH_SIZE], to_path[PATH_SIZE];
    RECT area;
    LONGLONG from, to;
    // The size of the frames that are played, or of the one that was read.
    int w, h;
    double seconds;
    // What the job writes to.
    IMFByteStream *file;
} job;

// What the job plays, for the window to pick up.
static SRWLOCK screen_lock = SRWLOCK_INIT;
static uint8_t *shown, *next;
static bool is_new;
// When the first frame was shown, or 0.
static LONGLONG started;

// `min` and `max` are macros in some versions of stdlib.h.
static LONGLONG least(LONGLONG a, LONGLONG b) { return a < b ? a : b; }
static LONGLONG most(LONGLONG a, LONGLONG b) { return a > b ? a : b; }

static void drop(void *thing) {
    if (thing) IUnknown_Release((IUnknown *)thing);
}

static LONGLONG now(void) {
    LARGE_INTEGER count, rate;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&rate);
    return count.QuadPart / rate.QuadPart * SECOND + count.QuadPart % rate.QuadPart * SECOND / rate.QuadPart;
}

// Returns false as soon as the job has to stop.
static bool wait_until(LONGLONG due) {
    // Negative times count from now.
    LARGE_INTEGER rest = {.QuadPart = now() - due};
    if (rest.QuadPart >= 0) return WaitForSingleObject(job.stop, 0) == WAIT_TIMEOUT;
    if (!SetWaitableTimer(job.timer, &rest, 0, NULL, NULL, FALSE)) return false;
    HANDLE either[] = {job.stop, job.timer};
    return WaitForMultipleObjects(2, either, FALSE, INFINITE) == WAIT_OBJECT_0 + 1;
}

static DWORD WINAPI run_job(void *unused) {
    (void)unused;
    // Both are only loaded when they are used, and calling into a missing one would end the app.
    if (!LoadLibraryExW(L"mfplat.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32) || !LoadLibraryExW(L"mfreadwrite.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        job.result = HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
        return 0;
    }
    job.result = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (FAILED(job.result)) return 0;
    job.result = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    if (SUCCEEDED(job.result)) {
        job.result = job.work();
        MFShutdown();
    }
    CoUninitialize();
    return 0;
}

// Waits for the job to finish its file.
static HRESULT end_job(void) {
    if (job.thread) {
        SetEvent(job.stop);
        WaitForSingleObject(job.thread, INFINITE);
        CloseHandle(job.thread);
    }
    if (job.stop) CloseHandle(job.stop);
    if (job.timer) CloseHandle(job.timer);
    job.thread = job.stop = job.timer = NULL;
    free(shown), free(next);
    shown = next = NULL, is_new = false, started = 0;
    return job.result;
}

static void read_path(const uint8_t *bytes, size_t len, wchar_t *out) {
    int count = len ? MultiByteToWideChar(CP_UTF8, 0, (const char *)bytes, (int)len, out, PATH_SIZE - 1) : 0;
    out[count] = 0;
    for (wchar_t *at = out; *at; at++) if (*at == L'/') *at = L'\\';
}

// Everything the job reads has to be set before.
static void start_job(HRESULT (*work)(void)) {
    job.work = work;
    job.result = E_FAIL;
    job.stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    // Other timers can be 16 ms late, which is a whole frame. Windows has had these since 2018.
    job.timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!job.timer) job.timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
    if (job.stop && job.timer) job.thread = CreateThread(NULL, 0, run_job, NULL, 0, NULL);
}

// ---- Writing ----

static HRESULT describe(const GUID *format, int w, int h, IMFMediaType **out) {
    HRESULT hr = MFCreateMediaType(out);
    THEN(IMFMediaType_SetGUID(*out, &MF_MT_MAJOR_TYPE, &MFMediaType_Video));
    THEN(IMFMediaType_SetGUID(*out, &MF_MT_SUBTYPE, format));
    THEN(IMFMediaType_SetUINT64(*out, &MF_MT_FRAME_SIZE, (UINT64)w << 32 | (UINT64)h));
    THEN(IMFMediaType_SetUINT64(*out, &MF_MT_FRAME_RATE, (UINT64)FRAME_RATE << 32 | 1));
    THEN(IMFMediaType_SetUINT64(*out, &MF_MT_PIXEL_ASPECT_RATIO, (UINT64)1 << 32 | 1));
    THEN(IMFMediaType_SetUINT32(*out, &MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
    // The colors that `to_nv12` makes.
    THEN(IMFMediaType_SetUINT32(*out, &MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709));
    THEN(IMFMediaType_SetUINT32(*out, &MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709));
    THEN(IMFMediaType_SetUINT32(*out, &MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709));
    THEN(IMFMediaType_SetUINT32(*out, &MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235));
    return hr;
}

static void close_file(void) {
    if (job.file) IMFByteStream_Close(job.file);
    drop(job.file);
    job.file = NULL;
}

static HRESULT try_writer(const wchar_t *path, int w, int h, bool is_hevc, bool is_software, bool is_plain, IMFSinkWriter **out) {
    IMFAttributes *options = NULL, *encoder = NULL;
    IMFMediaType *output = NULL, *input = NULL;
    IMFSinkWriter *writer = NULL;
    DWORD stream = 0;
    // A fifth of a bit for each pixel. Only counts where the encoder cannot hold a quality.
    LONGLONG rate = (LONGLONG)w * h * FRAME_RATE / 5;
    HRESULT hr = MFCreateAttributes(&options, 2);
    THEN(IMFAttributes_SetUINT32(options, &MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, !is_software));
    THEN(IMFAttributes_SetGUID(options, &MF_TRANSCODE_CONTAINERTYPE, &MFTranscodeContainerType_MPEG4));
    // Opened here, so that it can be closed for the next try.
    THEN(MFCreateFile(MF_ACCESSMODE_READWRITE, MF_OPENMODE_DELETE_IF_EXIST, MF_FILEFLAGS_NONE, path, &job.file));
    THEN(MFCreateSinkWriterFromURL(NULL, job.file, options, &writer));
    THEN(describe(is_hevc ? &MFVideoFormat_HEVC : &MFVideoFormat_H264, w, h, &output));
    THEN(IMFMediaType_SetUINT32(output, &MF_MT_AVG_BITRATE, (UINT32)least(most(rate, 2000000), 100000000)));
    // Without one every second, reading a frame would decode everything before it.
    THEN(IMFMediaType_SetUINT32(output, &MF_MT_MAX_KEYFRAME_SPACING, FRAME_RATE));
    if (!is_hevc) THEN(IMFMediaType_SetUINT32(output, &MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High));
    THEN(IMFSinkWriter_AddStream(writer, output, &stream));
    THEN(describe(&MFVideoFormat_NV12, w, h, &input));
    THEN(IMFMediaType_SetUINT32(input, &MF_MT_DEFAULT_STRIDE, (UINT32)w));
    if (!is_plain) {
        THEN(MFCreateAttributes(&encoder, 3));
        THEN(IMFAttributes_SetUINT32(encoder, &RATE_CONTROL, eAVEncCommonRateControlMode_Quality));
        THEN(IMFAttributes_SetUINT32(encoder, &QUALITY, 80));
        THEN(IMFAttributes_SetUINT32(encoder, &KEY_FRAMES, FRAME_RATE));
    }
    THEN(IMFSinkWriter_SetInputMediaType(writer, stream, input, encoder));
    THEN(IMFSinkWriter_BeginWriting(writer));
    drop(options), drop(encoder), drop(output), drop(input);
    if (SUCCEEDED(hr)) {
        *out = writer;
    } else {
        drop(writer);
        close_file();
    }
    return hr;
}

// Not every graphics card can hold a quality or takes every size, so each choice has one to fall back to.
// HEVC comes last. Only graphics cards make it, but also of displays wider than the 4096 pixels of H.264.
static HRESULT open_writer(const wchar_t *path, int w, int h, IMFSinkWriter **out) {
    HRESULT hr = E_FAIL;
    for (int i = 0; i < 8 && FAILED(hr); i++) hr = try_writer(path, w, h, i & 4, i & 2, i & 1, out);
    return hr;
}

// The encoder can still read the picture later, so nothing may write to it again.
static HRESULT write_frame(IMFSinkWriter *writer, IMFMediaBuffer *picture, LONGLONG at, LONGLONG length) {
    IMFSample *sample = NULL;
    HRESULT hr = MFCreateSample(&sample);
    THEN(IMFSample_AddBuffer(sample, picture));
    THEN(IMFSample_SetSampleTime(sample, at));
    THEN(IMFSample_SetSampleDuration(sample, length));
    THEN(IMFSinkWriter_WriteSample(writer, 0, sample));
    drop(sample);
    return hr;
}

// Finishes the file, or leaves none. What was written before `hr` failed is still a video.
static HRESULT close_writer(IMFSinkWriter *writer, const wchar_t *path, HRESULT hr) {
    if (writer) {
        HRESULT done = IMFSinkWriter_Finalize(writer);
        if (SUCCEEDED(done) || SUCCEEDED(hr)) hr = done;
        drop(writer);
        close_file();
    }
    if (FAILED(hr)) DeleteFileW(path);
    return hr;
}

// ---- Recording ----

// The display as Windows last drew it, without the pointer.
typedef struct {
    RECT area;
    int w, h;
    HDC desktop, canvas;
    HBITMAP bitmap;
    HGDIOBJ old;
    uint32_t *pixels;
    CURSORINFO pointer;
    ID3D11Device *device;
    ID3D11DeviceContext *context;
    // Where the graphics card leaves its pixels for the processor.
    ID3D11Texture2D *staging;
    IDXGIOutputDuplication *copies;
    // Where the area is on its display.
    D3D11_BOX box;
    // Frames until the graphics card is asked again, or 0 when it never worked.
    int retry;
} Screen;

static void close_copies(Screen *s) {
    drop(s->copies), drop(s->staging), drop(s->context), drop(s->device);
    s->copies = NULL, s->staging = NULL, s->context = NULL, s->device = NULL;
}

static HRESULT open_copies_of(Screen *s, IDXGIAdapter *adapter, IDXGIOutput *output) {
    IDXGIOutput1 *display = NULL;
    D3D11_TEXTURE2D_DESC about = {
        .Width = (UINT)s->w, .Height = (UINT)s->h, .MipLevels = 1, .ArraySize = 1, .Format = DXGI_FORMAT_B8G8R8A8_UNORM,
        .SampleDesc.Count = 1, .Usage = D3D11_USAGE_STAGING, .CPUAccessFlags = D3D11_CPU_ACCESS_READ,
    };
    HRESULT hr = D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &s->device, NULL, &s->context);
    THEN(ID3D11Device_CreateTexture2D(s->device, &about, NULL, &s->staging));
    THEN(IDXGIOutput_QueryInterface(output, &IID_IDXGIOutput1, (void **)&display));
    THEN(IDXGIOutput1_DuplicateOutput(display, (IUnknown *)s->device, &s->copies));
    drop(display);
    if (FAILED(hr)) close_copies(s);
    return hr;
}

// Looks for the display on every graphics card. Without one, or on a turned display, `grab` uses GDI.
static void open_copies(Screen *s) {
    IDXGIFactory1 *factory;
    IDXGIAdapter *adapter;
    IDXGIOutput *output;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory))) return;
    for (UINT i = 0; !s->copies && SUCCEEDED(IDXGIFactory1_EnumAdapters(factory, i, &adapter)); i++) {
        for (UINT j = 0; !s->copies && SUCCEEDED(IDXGIAdapter_EnumOutputs(adapter, j, &output)); j++) {
            DXGI_OUTPUT_DESC about;
            RECT part;
            if (SUCCEEDED(IDXGIOutput_GetDesc(output, &about)) && about.Rotation <= DXGI_MODE_ROTATION_IDENTITY &&
                IntersectRect(&part, &about.DesktopCoordinates, &s->area) && EqualRect(&part, &s->area)) {
                UINT x = (UINT)(s->area.left - about.DesktopCoordinates.left), y = (UINT)(s->area.top - about.DesktopCoordinates.top);
                s->box = (D3D11_BOX){.left = x, .top = y, .right = x + (UINT)s->w, .bottom = y + (UINT)s->h, .back = 1};
                open_copies_of(s, adapter, output);
            }
            drop(output);
        }
        drop(adapter);
    }
    drop(factory);
}

static bool copy_with_gdi(Screen *s) {
    bool is_copied = BitBlt(s->canvas, 0, 0, s->w, s->h, s->desktop, s->area.left, s->area.top, SRCCOPY | CAPTUREBLT);
    GdiFlush();
    return is_copied;
}

static HRESULT copy_texture(Screen *s, IDXGIResource *resource) {
    ID3D11Texture2D *texture = NULL;
    D3D11_MAPPED_SUBRESOURCE map;
    HRESULT hr = IDXGIResource_QueryInterface(resource, &IID_ID3D11Texture2D, (void **)&texture);
    if (FAILED(hr)) return hr;
    ID3D11DeviceContext_CopySubresourceRegion(s->context, (ID3D11Resource *)s->staging, 0, 0, 0, 0, (ID3D11Resource *)texture, 0, &s->box);
    drop(texture);
    hr = ID3D11DeviceContext_Map(s->context, (ID3D11Resource *)s->staging, 0, D3D11_MAP_READ, 0, &map);
    if (FAILED(hr)) return hr;
    for (int y = 0; y < s->h; y++) memcpy(s->pixels + (size_t)y * (size_t)s->w, (uint8_t *)map.pData + (size_t)y * map.RowPitch, (size_t)s->w * 4);
    ID3D11DeviceContext_Unmap(s->context, (ID3D11Resource *)s->staging, 0);
    return S_OK;
}

// Brings the pixels up to date. Returns whether they changed.
static bool grab(Screen *s) {
    if (!s->copies && s->retry && !--s->retry) {
        open_copies(s);
        if (!s->copies) s->retry = FRAME_RATE / 2;
    }
    if (s->copies) {
        DXGI_OUTDUPL_FRAME_INFO about;
        IDXGIResource *resource = NULL;
        HRESULT hr = IDXGIOutputDuplication_AcquireNextFrame(s->copies, 0, &about, &resource);
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) return false;
        if (SUCCEEDED(hr)) {
            // Without a time only the pointer moved, and the picture can be empty.
            bool is_drawn = about.LastPresentTime.QuadPart != 0;
            if (is_drawn) hr = copy_texture(s, resource);
            drop(resource);
            IDXGIOutputDuplication_ReleaseFrame(s->copies);
            if (SUCCEEDED(hr)) return is_drawn;
        }
        // Games, a new resolution, and the prompt for an administrator all end the copies.
        close_copies(s);
        s->retry = 1;
    }
    return copy_with_gdi(s);
}

static bool open_screen(Screen *s) {
    BITMAPINFO about = {.bmiHeader = {.biSize = sizeof(BITMAPINFOHEADER), .biWidth = s->w, .biHeight = -s->h, .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
    void *pixels = NULL;
    s->desktop = GetDC(NULL);
    s->canvas = CreateCompatibleDC(s->desktop);
    s->bitmap = CreateDIBSection(s->desktop, &about, DIB_RGB_COLORS, &pixels, NULL, 0);
    s->pixels = pixels;
    if (!s->desktop || !s->canvas || !s->bitmap) return false;
    s->old = SelectObject(s->canvas, s->bitmap);
    // The graphics card only sends a picture once something moves.
    if (!copy_with_gdi(s)) return false;
    open_copies(s);
    return true;
}

static void close_screen(Screen *s) {
    close_copies(s);
    if (s->old) SelectObject(s->canvas, s->old);
    if (s->bitmap) DeleteObject(s->bitmap);
    if (s->canvas) DeleteDC(s->canvas);
    if (s->desktop) ReleaseDC(NULL, s->desktop);
}

static bool has_pointer_moved(Screen *s) {
    CURSORINFO last = s->pointer;
    s->pointer = (CURSORINFO){.cbSize = sizeof(CURSORINFO)};
    if (!GetCursorInfo(&s->pointer)) s->pointer.flags = 0;
    return last.flags != s->pointer.flags || last.hCursor != s->pointer.hCursor ||
        last.ptScreenPos.x != s->pointer.ptScreenPos.x || last.ptScreenPos.y != s->pointer.ptScreenPos.y;
}

// BT.709 in the range of video.
static void to_nv12(const uint32_t *pixels, int w, int h, uint8_t *out) {
    uint8_t *colors = out + (size_t)w * (size_t)h;
    for (int y = 0; y < h; y++) {
        const uint32_t *row = pixels + (size_t)y * (size_t)w;
        uint8_t *light = out + (size_t)y * (size_t)w;
        for (int x = 0; x < w; x++) {
            uint32_t p = row[x];
            light[x] = (uint8_t)(((p >> 16 & 255) * 11966 + (p >> 8 & 255) * 40254 + (p & 255) * 4064 + (16 << 16) + (1 << 15)) >> 16);
        }
    }
    for (int y = 0; y < h / 2; y++) {
        const uint32_t *a = pixels + (size_t)y * 2 * (size_t)w, *b = a + w;
        uint8_t *color = colors + (size_t)y * (size_t)w;
        for (int x = 0; x < w / 2; x++) {
            // Two sums of four pixels fit into one number.
            uint32_t mix = 0, green = 0;
            for (int i = 0; i < 2; i++) {
                mix += (a[x * 2 + i] & 0xff00ff) + (b[x * 2 + i] & 0xff00ff);
                green += (a[x * 2 + i] >> 8 & 255) + (b[x * 2 + i] >> 8 & 255);
            }
            int red = (int)(mix >> 16), blue = (int)(mix & 0xffff), g = (int)green;
            color[x * 2] = (uint8_t)((blue * 28784 - g * 22189 - red * 6595 + (128 << 18) + (1 << 17)) >> 18);
            color[x * 2 + 1] = (uint8_t)((red * 28784 - g * 26145 - blue * 2639 + (128 << 18) + (1 << 17)) >> 18);
        }
    }
}

// A picture for the encoder, with the pointer in it.
static HRESULT make_picture(Screen *s, IMFMediaBuffer **out) {
    DWORD size = (DWORD)(s->w * s->h * 3 / 2);
    uint8_t *bytes;
    HRESULT hr = MFCreateMemoryBuffer(size, out);
    THEN(IMFMediaBuffer_Lock(*out, &bytes, NULL, NULL));
    if (FAILED(hr)) return hr;
    ICONINFO icon;
    RECT spot = {0}, all = {0, 0, s->w, s->h};
    uint32_t *under = NULL;
    if (s->pointer.flags == CURSOR_SHOWING && GetIconInfo(s->pointer.hCursor, &icon)) {
        BITMAP about = {0};
        GetObjectW(icon.hbmMask, sizeof(about), &about);
        int x = s->pointer.ptScreenPos.x - (int)icon.xHotspot - s->area.left, y = s->pointer.ptScreenPos.y - (int)icon.yHotspot - s->area.top;
        // One without colors has two pictures in its mask, one above the other. Taking both only copies more.
        RECT whole = {x, y, x + about.bmWidth, y + about.bmHeight};
        if (IntersectRect(&spot, &whole, &all)) under = malloc((size_t)(spot.right - spot.left) * (size_t)(spot.bottom - spot.top) * 4);
        if (under) {
            size_t width = (size_t)(spot.right - spot.left);
            for (LONG row = spot.top; row < spot.bottom; row++) memcpy(under + (size_t)(row - spot.top) * width, s->pixels + row * s->w + spot.left, width * 4);
            DrawIconEx(s->canvas, x, y, s->pointer.hCursor, 0, 0, 0, NULL, DI_NORMAL);
            GdiFlush();
        }
        DeleteObject(icon.hbmMask);
        if (icon.hbmColor) DeleteObject(icon.hbmColor);
    }
    to_nv12(s->pixels, s->w, s->h, bytes);
    if (under) {
        size_t width = (size_t)(spot.right - spot.left);
        for (LONG row = spot.top; row < spot.bottom; row++) memcpy(s->pixels + row * s->w + spot.left, under + (size_t)(row - spot.top) * width, width * 4);
        free(under);
    }
    IMFMediaBuffer_Unlock(*out);
    return IMFMediaBuffer_SetCurrentLength(*out, size);
}

static HRESULT record(void) {
    // Per monitor, version 2. Without it Windows hands back a scaled picture. Older ones do not have the function.
    typedef HANDLE(WINAPI *SetAwareness)(HANDLE);
    SetAwareness set_awareness = (SetAwareness)(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetThreadDpiAwarenessContext");
    if (set_awareness) set_awareness((HANDLE)(INT_PTR)-4);
    Screen s = {.area = job.area};
    POINT at = {0};
    MONITORINFO display = {.cbSize = sizeof(display)};
    GetCursorPos(&at);
    bool is_whole = IsRectEmpty(&s.area);
    if (!GetMonitorInfoW(is_whole ? MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST) : MonitorFromRect(&s.area, MONITOR_DEFAULTTONEAREST), &display)) return E_FAIL;
    if (is_whole) s.area = display.rcMonitor;
    // H.264 wants even sizes.
    s.w = most((s.area.right - s.area.left) & ~1, MIN_SIZE), s.h = most((s.area.bottom - s.area.top) & ~1, MIN_SIZE);
    s.area.left = most(least(s.area.left, display.rcMonitor.right - s.w), display.rcMonitor.left);
    s.area.top = most(least(s.area.top, display.rcMonitor.bottom - s.h), display.rcMonitor.top);
    s.area.right = s.area.left + s.w, s.area.bottom = s.area.top + s.h;

    IMFSinkWriter *writer = NULL;
    IMFMediaBuffer *picture = NULL;
    HRESULT hr = open_screen(&s) ? S_OK : E_FAIL;
    THEN(open_writer(job.path, s.w, s.h, &writer));
    LONGLONG start = now(), frame = 0;
    while (SUCCEEDED(hr)) {
        bool is_changed = grab(&s);
        if (has_pointer_moved(&s) || is_changed || !picture) {
            drop(picture);
            picture = NULL;
            hr = make_picture(&s, &picture);
        }
        THEN(write_frame(writer, picture, frame * SECOND / FRAME_RATE, FRAME));
        // A slow computer leaves frames out, and the others keep their time.
        frame = most(frame + 1, (now() - start) * FRAME_RATE / SECOND);
        if (!wait_until(start + frame * SECOND / FRAME_RATE)) break;
    }
    drop(picture);
    close_screen(&s);
    return close_writer(writer, job.path, hr);
}

// ---- Reading ----

// A decoded frame. Colors have half the size, and the two of them lie side by side.
typedef struct {
    IMFMediaBuffer *buffer;
    const uint8_t *light, *colors;
    size_t stride;
    int w, h;
} Picture;

static HRESULT open_reader(const wchar_t *path, IMFSourceReader **out) {
    IMFMediaType *type = NULL;
    HRESULT hr = MFCreateSourceReaderFromURL(path, NULL, out);
    THEN(IMFSourceReader_SetStreamSelection(*out, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE));
    THEN(IMFSourceReader_SetStreamSelection(*out, FIRST_VIDEO, TRUE));
    THEN(MFCreateMediaType(&type));
    THEN(IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video));
    THEN(IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFVideoFormat_NV12));
    THEN(IMFSourceReader_SetCurrentMediaType(*out, FIRST_VIDEO, NULL, type));
    drop(type);
    return hr;
}

static HRESULT seek(IMFSourceReader *reader, LONGLONG at) {
    PROPVARIANT to = {0};
    to.vt = VT_I8;
    to.hVal.QuadPart = at;
    return IMFSourceReader_SetCurrentPosition(reader, &(GUID){0}, &to);
}

static LONGLONG video_length(IMFSourceReader *reader) {
    PROPVARIANT length = {0};
    if (FAILED(IMFSourceReader_GetPresentationAttribute(reader, (DWORD)MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &length))) return 0;
    return length.vt == VT_UI8 ? (LONGLONG)length.uhVal.QuadPart : 0;
}

// The next frame that still shows at `at`, or the last one there is. Returns S_FALSE when there are none left.
// A seek only gets to the full frame before, so there can be many to pass over.
static HRESULT read_frame(IMFSourceReader *reader, LONGLONG at, IMFSample **out, LONGLONG *time, LONGLONG *length) {
    *out = NULL;
    for (;;) {
        DWORD flags = 0;
        LONGLONG start = 0;
        IMFSample *sample = NULL;
        HRESULT hr = IMFSourceReader_ReadSample(reader, FIRST_VIDEO, 0, NULL, &flags, &start, &sample);
        if (SUCCEEDED(hr) && flags & MF_SOURCE_READERF_ERROR) hr = E_FAIL;
        if (FAILED(hr)) {
            drop(sample), drop(*out);
            *out = NULL;
            return hr;
        }
        if (sample) {
            drop(*out);
            *out = sample, *time = start;
            if (FAILED(IMFSample_GetSampleDuration(sample, length)) || *length <= 0) *length = FRAME;
            if (*time + *length > at) return S_OK;
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) return *out ? S_OK : S_FALSE;
        if (WaitForSingleObject(job.stop, 0) == WAIT_OBJECT_0) {
            drop(*out);
            *out = NULL;
            return E_ABORT;
        }
    }
}

// Every opened picture has to be closed.
static HRESULT open_picture(IMFSourceReader *reader, IMFSample *sample, Picture *p) {
    IMFMediaType *type = NULL;
    UINT64 size = 0;
    UINT32 stride = 0;
    MFVideoArea part;
    uint8_t *bytes = NULL;
    DWORD len = 0;
    *p = (Picture){0};
    HRESULT hr = IMFSourceReader_GetCurrentMediaType(reader, FIRST_VIDEO, &type);
    THEN(IMFMediaType_GetUINT64(type, &MF_MT_FRAME_SIZE, &size));
    THEN(IMFSample_ConvertToContiguousBuffer(sample, &p->buffer));
    if (SUCCEEDED(hr)) {
        // Decoders round the size up to whole blocks, and say which part of it is the picture.
        int whole_h = (int)(size & 0xffffffff), x = 0, y = 0;
        p->w = (int)(size >> 32), p->h = whole_h;
        if (FAILED(IMFMediaType_GetUINT32(type, &MF_MT_DEFAULT_STRIDE, &stride)) || (int32_t)stride < p->w) stride = (UINT32)p->w;
        if (SUCCEEDED(IMFMediaType_GetBlob(type, &MF_MT_MINIMUM_DISPLAY_APERTURE, (UINT8 *)&part, sizeof(part), NULL)) &&
            part.OffsetX.value >= 0 && part.OffsetY.value >= 0 && part.Area.cx > 0 && part.Area.cy > 0 &&
            part.OffsetX.value + part.Area.cx <= p->w && part.OffsetY.value + part.Area.cy <= p->h) {
            x = part.OffsetX.value & ~1, y = part.OffsetY.value & ~1, p->w = part.Area.cx, p->h = part.Area.cy;
        }
        p->w &= ~1, p->h &= ~1;
        p->stride = stride;
        hr = IMFMediaBuffer_Lock(p->buffer, &bytes, NULL, &len);
        if (SUCCEEDED(hr) && (p->w <= 0 || p->h <= 0 || len < p->stride * (size_t)whole_h * 3 / 2)) {
            IMFMediaBuffer_Unlock(p->buffer);
            hr = MF_E_INVALIDMEDIATYPE;
        }
        if (SUCCEEDED(hr)) {
            p->light = bytes + (size_t)y * p->stride + x;
            p->colors = bytes + (size_t)(whole_h + y / 2) * p->stride + x;
        }
    }
    drop(type);
    if (FAILED(hr)) drop(p->buffer);
    return hr;
}

static void close_picture(Picture *p) {
    IMFMediaBuffer_Unlock(p->buffer);
    drop(p->buffer);
}

static uint8_t to_byte(float value) {
    return value <= 0 ? 0 : value >= 255 ? 255 : (uint8_t)(value + 0.5f);
}

// Writes the picture as opaque RGBA in another size. Smaller ones mix every pixel in, so that text stays readable.
static bool to_rgba(const Picture *p, uint8_t *rgba, int w, int h) {
    // `edges` are the left edges of the new pixels in 256ths of the old ones, and `sums` add up the old row.
    uint32_t *edges = malloc(((size_t)w + 1) * 4), *sums = malloc(((size_t)p->w + 2) * 4), *light = malloc((size_t)w * 4);
    bool is_ready = edges && sums && light;
    for (int x = 0; is_ready && x <= w; x++) edges[x] = (uint32_t)((int64_t)x * p->w * 256 / w);
    for (int y = 0; is_ready && y < h; y++) {
        uint32_t top = (uint32_t)((int64_t)y * p->h * 256 / h), bottom = (uint32_t)((int64_t)(y + 1) * p->h * 256 / h);
        memset(light, 0, (size_t)w * 4);
        for (uint32_t row = top / 256; row * 256 < bottom; row++) {
            uint32_t share = (uint32_t)(least(bottom, (row + 1) * 256) - most(top, row * 256));
            const uint8_t *from = p->light + row * p->stride;
            sums[0] = 0;
            for (int x = 0; x < p->w; x++) sums[x + 1] = sums[x] + from[x];
            sums[p->w + 1] = sums[p->w];
            uint32_t left = 0;
            for (int x = 0; x < w; x++) {
                uint32_t at = edges[x + 1] >> 8, right = sums[at] * 256 + (sums[at + 1] - sums[at]) * (edges[x + 1] & 255);
                light[x] += (right - left) * share;
                left = right;
            }
        }
        const uint8_t *colors = p->colors + (size_t)((int64_t)y * p->h / h / 2) * p->stride;
        for (int x = 0; x < w; x++, rgba += 4) {
            const uint8_t *color = colors + (edges[x] >> 9) * 2;
            float l = ((float)light[x] / (float)((edges[x + 1] - edges[x]) * (bottom - top)) - 16) * (255.0f / 219);
            float b = (float)(color[0] - 128) * (255.0f / 224), r = (float)(color[1] - 128) * (255.0f / 224);
            rgba[0] = to_byte(l + 1.5748f * r);
            rgba[1] = to_byte(l - 0.18733f * b - 0.46813f * r);
            rgba[2] = to_byte(l + 1.8556f * b);
            rgba[3] = 255;
        }
    }
    free(edges), free(sums), free(light);
    return is_ready;
}

static HRESULT peek(void) {
    IMFSourceReader *reader = NULL;
    IMFSample *sample = NULL;
    Picture p;
    LONGLONG time, length;
    HRESULT hr = open_reader(job.path, &reader);
    if (SUCCEEDED(hr)) {
        LONGLONG all = video_length(reader);
        job.seconds = (double)all / SECOND;
        // Nothing shows any more right at the end.
        LONGLONG at = most(least(job.from, all - FRAME), 0);
        hr = seek(reader, at);
        THEN(read_frame(reader, at, &sample, &time, &length));
        if (hr == S_FALSE) hr = MF_E_END_OF_STREAM;
    }
    THEN(open_picture(reader, sample, &p));
    if (SUCCEEDED(hr)) {
        job.w = least(p.w, PEEK_WIDTH);
        job.h = most((int)((int64_t)p.h * job.w / p.w + 1) & ~1, 2);
        size_t size = (size_t)job.w * (size_t)job.h * 4;
        uint8_t *rgba = malloc(size);
        if (rgba && to_rgba(&p, rgba, job.w, job.h)) snapfang_capture_keep(rgba, size);
        else free(rgba), hr = E_OUTOFMEMORY;
        close_picture(&p);
    }
    drop(sample), drop(reader);
    return hr;
}

static HRESULT play(void) {
    IMFSourceReader *reader = NULL;
    LONGLONG at = job.from, last = 0;
    HRESULT hr = open_reader(job.path, &reader);
    THEN(seek(reader, job.from));
    while (SUCCEEDED(hr)) {
        IMFSample *sample = NULL;
        Picture p;
        LONGLONG time, length;
        hr = read_frame(reader, at, &sample, &time, &length);
        if (hr != S_OK) break;
        at = 0;
        LONGLONG due = most(time - job.from, 0), late = started ? now() - started - due : 0;
        // A slow computer shows fewer frames first, and then plays slower.
        bool is_skipped = late > FRAME && now() - last < SECOND / 10;
        if (time < job.to && !is_skipped) {
            hr = open_picture(reader, sample, &p);
            if (SUCCEEDED(hr)) {
                if (!to_rgba(&p, next, job.w, job.h)) hr = E_OUTOFMEMORY;
                close_picture(&p);
            }
        }
        drop(sample);
        if (FAILED(hr) || time >= job.to) break;
        if (is_skipped) continue;
        AcquireSRWLockExclusive(&screen_lock);
        if (!started) started = now() - due;
        else if (late > SECOND / 5) started += late;
        ReleaseSRWLockExclusive(&screen_lock);
        if (!wait_until(started + due)) break;
        AcquireSRWLockExclusive(&screen_lock);
        uint8_t *old = shown;
        shown = next, next = old, is_new = true;
        ReleaseSRWLockExclusive(&screen_lock);
        last = now();
    }
    // The last frame stays for its time too.
    if (SUCCEEDED(hr) && started) wait_until(started + job.to - job.from);
    drop(reader);
    return hr;
}

static HRESULT trim(void) {
    IMFSourceReader *reader = NULL;
    IMFSinkWriter *writer = NULL;
    LONGLONG at = job.from;
    HRESULT hr = open_reader(job.path, &reader);
    THEN(seek(reader, job.from));
    while (SUCCEEDED(hr)) {
        IMFSample *sample = NULL;
        IMFMediaBuffer *copy = NULL;
        Picture p;
        LONGLONG time, length;
        uint8_t *bytes;
        hr = read_frame(reader, at, &sample, &time, &length);
        if (hr != S_OK || time >= job.to) {
            drop(sample);
            break;
        }
        at = 0;
        hr = open_picture(reader, sample, &p);
        if (SUCCEEDED(hr)) {
            DWORD size = (DWORD)(p.w * p.h * 3 / 2);
            if (!writer) hr = open_writer(job.to_path, p.w, p.h, &writer);
            THEN(MFCreateMemoryBuffer(size, &copy));
            THEN(IMFMediaBuffer_Lock(copy, &bytes, NULL, NULL));
            if (SUCCEEDED(hr)) {
                for (int y = 0; y < p.h; y++, bytes += p.w) memcpy(bytes, p.light + (size_t)y * p.stride, (size_t)p.w);
                for (int y = 0; y < p.h / 2; y++, bytes += p.w) memcpy(bytes, p.colors + (size_t)y * p.stride, (size_t)p.w);
                IMFMediaBuffer_Unlock(copy);
            }
            THEN(IMFMediaBuffer_SetCurrentLength(copy, size));
            close_picture(&p);
        }
        // The first frame can have begun before the start, and the last one can go on after the end.
        LONGLONG start = most(time, job.from);
        THEN(write_frame(writer, copy, start - job.from, least(time + length, job.to) - start));
        drop(copy), drop(sample);
        if (SUCCEEDED(hr) && WaitForSingleObject(job.stop, 0) == WAIT_OBJECT_0) hr = E_ABORT;
    }
    drop(reader);
    if (SUCCEEDED(hr) && !writer) hr = MF_E_END_OF_STREAM;
    // Unlike a recording, half of a trim is worth nothing.
    HRESULT done = close_writer(writer, job.to_path, hr);
    return FAILED(hr) ? hr : done;
}

// ---- What Blood calls ----

void snapfang_record_start(const uint8_t *path, size_t path_len, int32_t x, int32_t y, int32_t w, int32_t h) {
    end_job();
    read_path(path, path_len, job.path);
    job.area = (RECT){x, y, x + w, y + h};
    start_job(record);
}

void snapfang_trim_start(const uint8_t *path, size_t path_len, const uint8_t *to_path, size_t to_path_len, double from, double to) {
    end_job();
    read_path(path, path_len, job.path);
    read_path(to_path, to_path_len, job.to_path);
    job.from = (LONGLONG)(from * SECOND), job.to = (LONGLONG)(to * SECOND);
    start_job(trim);
}

int32_t snapfang_job_is_running(void) {
    return job.thread && WaitForSingleObject(job.thread, 0) == WAIT_TIMEOUT;
}

int32_t snapfang_job_stop(void) {
    HRESULT hr = end_job();
    return FAILED(hr) ? hr : 0;
}

int32_t snapfang_video_peek(const uint8_t *path, size_t path_len, double at, int32_t *w, int32_t *h, double *seconds) {
    end_job();
    read_path(path, path_len, job.path);
    job.from = (LONGLONG)(at * SECOND);
    start_job(peek);
    // Stopping would keep the frame from being read.
    if (job.thread) WaitForSingleObject(job.thread, INFINITE);
    if (FAILED(end_job())) return 0;
    *w = job.w, *h = job.h, *seconds = job.seconds;
    return 1;
}

void snapfang_video_open(const uint8_t *path, size_t path_len, double from, double to, int32_t w, int32_t h) {
    end_job();
    read_path(path, path_len, job.path);
    job.from = (LONGLONG)(from * SECOND), job.to = (LONGLONG)(to * SECOND);
    job.w = w, job.h = h;
    size_t size = w > 0 && h > 0 ? (size_t)w * (size_t)h * 4 : 0;
    shown = size ? malloc(size) : NULL, next = size ? malloc(size) : NULL;
    if (shown && next) start_job(play);
}

int32_t snapfang_video_frame(uint8_t *rgba, size_t rgba_len, double *at) {
    if (!job.thread || !rgba || rgba_len != (size_t)job.w * (size_t)job.h * 4) return -2;
    // Asked first, so that the last frame is not missed.
    bool is_over = !snapfang_job_is_running();
    int32_t state = 0;
    AcquireSRWLockExclusive(&screen_lock);
    if (started) *at = (double)most(least(job.from + now() - started, job.to), job.from) / SECOND;
    if (is_new) {
        memcpy(rgba, shown, rgba_len);
        is_new = false;
        state = 1;
    } else if (is_over) {
        state = started && SUCCEEDED(job.result) ? -1 : -2;
    }
    ReleaseSRWLockExclusive(&screen_lock);
    return state;
}

void snapfang_video_close(void) {
    end_job();
}
