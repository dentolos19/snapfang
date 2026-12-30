#import <AppKit/AppKit.h>
#import <AVFoundation/AVFoundation.h>
#import <QuartzCore/QuartzCore.h>
#include "tray.h"

#define PORT_NAME CFSTR("me.dennise.snapfang.tray")

static int32_t chosen = -1;
static NSStatusItem *item;
static NSString *shown_menu;

@interface SnapfangTray : NSObject
@end
@implementation SnapfangTray
- (void)choose:(NSMenuItem *)sender {
    chosen = (int32_t)sender.tag;
}
@end
static SnapfangTray *target;

static CFDataRef receive(CFMessagePortRef port, SInt32 code, CFDataRef data, void *info) {
    (void)port, (void)data, (void)info;
    chosen = code;
    return NULL;
}

int32_t snapfang_tray_send(int32_t code) {
    CFMessagePortRef other = CFMessagePortCreateRemote(NULL, PORT_NAME);
    if (!other) return 0;
    // The other one may be busy with a capture for a moment, but it is there.
    CFMessagePortSendRequest(other, code, NULL, 5.0, 0.0, NULL, NULL);
    CFRelease(other);
    return 1;
}

void snapfang_tray_open(void) {
    CFMessagePortRef port = CFMessagePortCreateLocal(NULL, PORT_NAME, receive, NULL, NULL);
    if (port) {
        CFRunLoopSourceRef source = CFMessagePortCreateRunLoopSource(NULL, port, 0);
        CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
        CFRelease(source);
    }
    target = [SnapfangTray new];
    item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    item.button.imagePosition = NSImageLeft;
    item.button.font = [NSFont monospacedDigitSystemFontOfSize:NSFont.systemFontSize weight:NSFontWeightRegular];
}

int32_t snapfang_tray_is_shown(void) {
    return item != nil;
}

static NSImage *logo(void) {
    NSBitmapImageRep *pixels = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
                                                                       pixelsWide:TRAY_ICON_SIZE
                                                                       pixelsHigh:TRAY_ICON_SIZE
                                                                    bitsPerSample:8
                                                                  samplesPerPixel:4
                                                                         hasAlpha:YES
                                                                         isPlanar:NO
                                                                   colorSpaceName:NSDeviceRGBColorSpace
                                                                      bytesPerRow:TRAY_ICON_SIZE * 4
                                                                     bitsPerPixel:32];
    for (int i = 0; i < TRAY_ICON_SIZE * TRAY_ICON_SIZE; i++) {
        uint8_t *pixel = pixels.bitmapData + i * 4;
        pixel[0] = pixel[1] = pixel[2] = 0;
        pixel[3] = (uint8_t)(tray_pixel(i % TRAY_ICON_SIZE, i / TRAY_ICON_SIZE, 0) >> 24);
    }
    // Two pixels for each point, as on a Retina display.
    NSImage *image = [[NSImage alloc] initWithSize:NSMakeSize(TRAY_ICON_SIZE / 2, TRAY_ICON_SIZE / 2)];
    [image addRepresentation:pixels];
    image.template = YES;
    image.accessibilityDescription = @"Snapfang";
    return image;
}

static NSString *text(const uint8_t *bytes, size_t len) {
    return [[NSString alloc] initWithBytes:bytes length:len encoding:NSUTF8StringEncoding] ?: @"";
}

void snapfang_tray_set(const uint8_t *menu, size_t menu_len, const uint8_t *title, size_t title_len, int32_t is_recording) {
    @autoreleasepool {
        item.button.title = text(title, title_len);
        NSString *lines = text(menu, menu_len);
        // Only the title changes from second to second, and a new menu would close the one that is open.
        if ([lines isEqualToString:shown_menu]) return;
        shown_menu = lines;
        NSImage *image;
        if (is_recording) {
            // A template image takes the color of the menu bar, and a recording has to stand out.
            image = [[NSImage imageWithSystemSymbolName:@"record.circle.fill"
                               accessibilityDescription:@"Snapfang is recording"] imageWithSymbolConfiguration:
                [NSImageSymbolConfiguration configurationWithPaletteColors:@[NSColor.whiteColor, NSColor.systemRedColor]]];
        } else {
            image = logo();
        }
        item.button.image = image;
        NSMenu *next = [NSMenu new];
        for (NSString *line in [lines componentsSeparatedByString:@"\n"]) {
            NSRange space = [line rangeOfString:@" "];
            if (space.location == NSNotFound) {
                if (line.length > 0) [next addItem:NSMenuItem.separatorItem];
                continue;
            }
            NSMenuItem *entry = [next addItemWithTitle:[line substringFromIndex:space.location + 1]
                                                action:@selector(choose:)
                                         keyEquivalent:@""];
            entry.target = target;
            entry.tag = line.integerValue;
        }
        item.menu = next;
    }
}

int32_t snapfang_tray_poll(void) {
    int32_t code = chosen;
    chosen = -1;
    return code;
}

int32_t snapfang_output_at(int32_t x, int32_t y) {
    (void)x, (void)y;
    return -1;
}

int32_t snapfang_trash(const uint8_t *path, size_t path_len) {
    @autoreleasepool {
        NSURL *file = [NSURL fileURLWithPath:text(path, path_len)];
        return [NSFileManager.defaultManager trashItemAtURL:file resultingItemURL:nil error:nil];
    }
}

int32_t snapfang_copy_png(const uint8_t *png, size_t png_len) {
    @autoreleasepool {
        NSPasteboard *board = NSPasteboard.generalPasteboard;
        [board clearContents];
        return [board setData:[NSData dataWithBytes:png length:png_len] forType:NSPasteboardTypePNG];
    }
}

void snapfang_open_terminal(void) {}

// Not public, but the only way that needs no permission and leaves the saved settings alone.
extern CGError CGSSetSymbolicHotKeyEnabled(int32_t key, bool is_enabled);

// Cmd + Shift + 3, 4, and 5.
static const int32_t system_keys[] = {28, 30, 184};
static bool has_keys;

// macOS would remember this until the user signs out, even after a quit.
static void give_keys_back(void) {
    if (!has_keys) return;
    has_keys = false;
    @autoreleasepool {
        NSDictionary *saved = [[[NSUserDefaults alloc] initWithSuiteName:@"com.apple.symbolichotkeys"] dictionaryForKey:@"AppleSymbolicHotKeys"];
        for (size_t i = 0; i < sizeof(system_keys) / sizeof(*system_keys); i++) {
            // The ones the user turned off stay off.
            NSNumber *is_on = saved[@(system_keys[i]).stringValue][@"enabled"];
            CGSSetSymbolicHotKeyEnabled(system_keys[i], !is_on || is_on.boolValue);
        }
    }
}

void snapfang_take_keys(const uint8_t *keys, size_t keys_len) {
    (void)keys;
    static bool is_ready;
    if (!keys_len) {
        give_keys_back();
        return;
    }
    if (!is_ready) is_ready = !atexit(give_keys_back);
    has_keys = true;
    for (size_t i = 0; i < sizeof(system_keys) / sizeof(*system_keys); i++) CGSSetSymbolicHotKeyEnabled(system_keys[i], false);
}

static AVPlayer *player;
static AVPlayerItemVideoOutput *frames;
static bool is_at_end;
static id end_watcher;

void snapfang_video_open(const uint8_t *path, size_t path_len, double from, double to, int32_t w, int32_t h) {
    @autoreleasepool {
        frames = [[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:@{
            (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
            (id)kCVPixelBufferWidthKey: @(w),
            (id)kCVPixelBufferHeightKey: @(h),
        }];
        AVPlayerItem *video = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:text(path, path_len)]];
        [video addOutput:frames];
        video.forwardPlaybackEndTime = CMTimeMakeWithSeconds(to, 600);
        is_at_end = false;
        end_watcher = [NSNotificationCenter.defaultCenter addObserverForName:AVPlayerItemDidPlayToEndTimeNotification
                                                                      object:video
                                                                       queue:NSOperationQueue.mainQueue
                                                                  usingBlock:^(NSNotification *note) {
            (void)note;
            is_at_end = true;
        }];
        player = [AVPlayer playerWithPlayerItem:video];
        player.actionAtItemEnd = AVPlayerActionAtItemEndPause;
        [player seekToTime:CMTimeMakeWithSeconds(from, 600) toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero];
        [player play];
    }
}

int32_t snapfang_video_frame(uint8_t *rgba, size_t rgba_len, double *at) {
    @autoreleasepool {
        if (player.currentItem.status == AVPlayerItemStatusFailed) return -2;
        if (is_at_end) return -1;
        if (player.currentItem.status != AVPlayerItemStatusReadyToPlay) return 0;
        CMTime now = [frames itemTimeForHostTime:CACurrentMediaTime()];
        // Nothing moves on the screen for long, and then the video has no new frames either.
        if (player.timeControlStatus == AVPlayerTimeControlStatusPlaying) *at = CMTimeGetSeconds(now);
        if (![frames hasNewPixelBufferForItemTime:now]) return 0;
        CVPixelBufferRef picture = [frames copyPixelBufferForItemTime:now itemTimeForDisplay:NULL];
        if (!picture) return 0;
        CVPixelBufferLockBaseAddress(picture, kCVPixelBufferLock_ReadOnly);
        const uint8_t *base = CVPixelBufferGetBaseAddress(picture);
        size_t w = CVPixelBufferGetWidth(picture), h = CVPixelBufferGetHeight(picture), stride = CVPixelBufferGetBytesPerRow(picture);
        bool fits = base && w * h * 4 == rgba_len;
        for (size_t y = 0; fits && y < h; y++) {
            const uint32_t *from = (const uint32_t *)(base + y * stride);
            uint32_t *to = (uint32_t *)(rgba + y * w * 4);
            // Swaps blue and red, and leaves nothing see-through.
            for (size_t x = 0; x < w; x++) to[x] = 0xff000000u | (from[x] & 0xff00u) | (from[x] & 0xffu) << 16 | (from[x] >> 16 & 0xffu);
        }
        CVPixelBufferUnlockBaseAddress(picture, kCVPixelBufferLock_ReadOnly);
        CVPixelBufferRelease(picture);
        return fits ? 1 : -2;
    }
}

void snapfang_video_close(void) {
    [player pause];
    if (end_watcher) [NSNotificationCenter.defaultCenter removeObserver:end_watcher];
    player = nil, frames = nil, end_watcher = nil;
}
