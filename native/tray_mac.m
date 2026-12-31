#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#import <AVFoundation/AVFoundation.h>
#import <QuartzCore/QuartzCore.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include "tray.h"

#define PORT_NAME CFSTR("me.dennise.snapfang.tray")

static int32_t chosen = -1;
static NSStatusItem *item;
static NSString *shown_menu;

// Ends the wait for the next event, so that the code is polled at once.
static void wake_app(void) {
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined
                                        location:NSZeroPoint
                                   modifierFlags:0
                                       timestamp:0
                                    windowNumber:0
                                         context:nil
                                         subtype:0
                                           data1:0
                                           data2:0]
             atStart:YES];
}

@interface SnapfangTray : NSObject
@end
@implementation SnapfangTray
- (void)choose:(NSMenuItem *)sender {
    chosen = (int32_t)sender.tag;
    wake_app();
}
@end
static SnapfangTray *target;

static CFDataRef receive(CFMessagePortRef port, SInt32 code, CFDataRef data, void *info) {
    (void)port, (void)data, (void)info;
    chosen = code;
    wake_app();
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
    static NSImage *image;
    if (image) return image;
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
    image = [[NSImage alloc] initWithSize:NSMakeSize(TRAY_ICON_SIZE / 2, TRAY_ICON_SIZE / 2)];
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

float snapfang_main_display_height(void) {
    @autoreleasepool {
        return NSScreen.screens.count > 0 ? (float)NSScreen.screens.firstObject.frame.size.height : 0.0f;
    }
}

static CGImageRef captured_image;

static bool wait_for(dispatch_semaphore_t done) {
    return dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0;
}

API_AVAILABLE(macos(14.0))
static SCDisplay *display_at(NSArray<SCDisplay *> *displays, CGRect area) {
    for (SCDisplay *display in displays) {
        CGRect frame = display.frame;
        if (fabs(frame.origin.x - area.origin.x) <= 2 && fabs(frame.origin.y - area.origin.y) <= 2
            && fabs(frame.size.width - area.size.width) <= 2 && fabs(frame.size.height - area.size.height) <= 2) return display;
    }
    for (SCDisplay *display in displays) {
        if (CGRectContainsPoint(display.frame, CGPointMake(CGRectGetMidX(area), CGRectGetMidY(area)))) return display;
    }
    return displays.firstObject;
}

// A display as the system captures it, and how many pixels one of its points is.
API_AVAILABLE(macos(14.0))
@interface SnapfangSource : NSObject {
@public
    SCContentFilter *filter;
    CGSize size;
    double scale;
}
@end
@implementation SnapfangSource
@end

API_AVAILABLE(macos(14.0))
static SnapfangSource *find_source(CGRect area, bool exclude_self) {
    // The answer comes on another thread, so waiting here blocks nothing it needs.
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block SCShareableContent *content;
    [SCShareableContent getShareableContentExcludingDesktopWindows:NO
                                               onScreenWindowsOnly:YES
                                                 completionHandler:^(SCShareableContent *found, NSError *error) {
        if (!error) content = found;
        dispatch_semaphore_signal(done);
    }];
    // Also ends here when the user has not allowed screen recording.
    if (!wait_for(done) || !content) return nil;
    SCDisplay *display = display_at(content.displays, area);
    if (!display) return nil;

    SnapfangSource *source = [SnapfangSource new];
    source->size = CGSizeMake(display.width, display.height);
    source->scale = 1.0;
    for (NSScreen *screen in NSScreen.screens) {
        if (((NSNumber *)screen.deviceDescription[@"NSScreenNumber"]).unsignedIntValue == display.displayID) source->scale = screen.backingScaleFactor;
    }
    NSMutableArray<SCRunningApplication *> *excluded = [NSMutableArray new];
    for (SCRunningApplication *app in content.applications) {
        if (exclude_self && app.processID == getpid()) [excluded addObject:app];
    }
    source->filter = [[SCContentFilter alloc] initWithDisplay:display excludingApplications:excluded exceptingWindows:@[]];
    return source;
}

// Keeps a picture of `w` by `h` pixels. `part` is in points of the display, and empty for all of it.
API_AVAILABLE(macos(14.0))
static bool take_picture(SnapfangSource *source, CGRect part, size_t w, size_t h) {
    SCStreamConfiguration *config = [SCStreamConfiguration new];
    if (!CGRectIsEmpty(part)) config.sourceRect = part;
    config.width = w;
    config.height = h;
    config.showsCursor = NO;
    config.pixelFormat = kCVPixelFormatType_32BGRA;
    config.colorSpaceName = kCGColorSpaceSRGB;
    config.scalesToFit = NO;

    dispatch_semaphore_t taken = dispatch_semaphore_create(0);
    // An object, so that a picture that comes after the wait is still released.
    __block id picture;
    [SCScreenshotManager captureImageWithFilter:source->filter
                                  configuration:config
                              completionHandler:^(CGImageRef image, NSError *error) {
        if (!error) picture = (__bridge id)image;
        dispatch_semaphore_signal(taken);
    }];
    if (!wait_for(taken) || !picture) return false;
    captured_image = (CGImageRef)CFBridgingRetain(picture);
    return true;
}

static void drop_picture(CGImageRef *kept) {
    CGImageRelease(*kept);
    *kept = NULL;
}

int32_t snapfang_capture_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self, int32_t *out_w, int32_t *out_h) {
    drop_picture(&captured_image);
    if (@available(macOS 14.0, *)) {
        @autoreleasepool {
            // Asked anew each time, so that a new window or display is never missed.
            SnapfangSource *source = find_source(CGRectMake(x, y, w, h), exclude_self);
            if (!source) return -1;
            if (!take_picture(source, CGRectZero, (size_t)llround(source->size.width * source->scale), (size_t)llround(source->size.height * source->scale))) return -1;
            *out_w = (int32_t)CGImageGetWidth(captured_image);
            *out_h = (int32_t)CGImageGetHeight(captured_image);
            if (*out_w > 0 && *out_h > 0) return 1;
            drop_picture(&captured_image);
            return -1;
        }
    }
    return 0;
}

// The source of the page that is being scrolled, which takes far longer to find than to capture.
static id scrolled;
static CGRect scrolled_area;

void snapfang_capture_scroll_end(void) { scrolled = nil; }

int32_t snapfang_capture_scroll_take(int32_t x, int32_t y, int32_t w, int32_t h, int32_t exclude_self,
                                     int32_t part_x, int32_t part_y, int32_t part_w, int32_t part_h) {
    drop_picture(&captured_image);
    if (@available(macOS 14.0, *)) {
        @autoreleasepool {
            CGRect area = CGRectMake(x, y, w, h);
            if (!scrolled || !CGRectEqualToRect(area, scrolled_area)) scrolled = find_source(area, exclude_self);
            scrolled_area = area;
            SnapfangSource *source = scrolled;
            if (!source) return -1;
            double scale = source->scale;
            CGRect part = CGRectMake(part_x / scale, part_y / scale, part_w / scale, part_h / scale);
            if (part_w > 0 && part_h > 0 && CGRectContainsRect((CGRect){.size = source->size}, part)
                && take_picture(source, part, (size_t)part_w, (size_t)part_h)
                && CGImageGetWidth(captured_image) == (size_t)part_w && CGImageGetHeight(captured_image) == (size_t)part_h) return 1;
            // The display may have changed.
            drop_picture(&captured_image);
            scrolled = nil;
            return -1;
        }
    }
    return 0;
}

// Turns rows of BGRA into RGBA without gaps, and leaves nothing see-through.
static void copy_bgra(uint8_t *rgba, const uint8_t *base, size_t stride, size_t w, size_t h) {
    for (size_t y = 0; y < h; y++) {
        const uint32_t *from = (const uint32_t *)(base + y * stride);
        uint32_t *to = (uint32_t *)(rgba + y * w * 4);
        for (size_t x = 0; x < w; x++) to[x] = 0xff000000u | (from[x] & 0xff00u) | (from[x] & 0xffu) << 16 | (from[x] >> 16 & 0xffu);
    }
}

static bool is_srgb_bgra(CGImageRef image) {
    CGBitmapInfo info = CGImageGetBitmapInfo(image);
    CGImageAlphaInfo alpha = CGImageGetAlphaInfo(image);
    if (CGImageGetBitsPerComponent(image) != 8 || CGImageGetBitsPerPixel(image) != 32) return false;
    if ((info & kCGBitmapByteOrderMask) != kCGBitmapByteOrder32Little) return false;
    if (alpha != kCGImageAlphaPremultipliedFirst && alpha != kCGImageAlphaNoneSkipFirst && alpha != kCGImageAlphaFirst) return false;
    CGColorSpaceRef space = CGImageGetColorSpace(image);
    CFStringRef name = space ? CGColorSpaceCopyName(space) : NULL;
    bool is_srgb = name && CFEqual(name, kCGColorSpaceSRGB);
    if (name) CFRelease(name);
    return is_srgb;
}

// Lets the system convert any other format, and any color space but `space`.
static bool draw_image(uint8_t *rgba, CGImageRef image, size_t w, size_t h, CGColorSpaceRef space) {
    CGContextRef canvas = CGBitmapContextCreate(rgba, w, h, 8, w * 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    if (!canvas) return false;
    CGRect all = CGRectMake(0, 0, (CGFloat)w, (CGFloat)h);
    // On white nothing stays see-through.
    CGContextSetRGBFillColor(canvas, 1, 1, 1, 1);
    CGContextFillRect(canvas, all);
    CGContextDrawImage(canvas, all, image);
    CGContextRelease(canvas);
    return true;
}

int32_t snapfang_capture_copy(uint8_t *rgba, size_t rgba_len) {
    CGImageRef image = captured_image;
    captured_image = NULL;
    if (!image) return 0;
    size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image), stride = CGImageGetBytesPerRow(image);
    bool is_copied = false;
    if (rgba && rgba_len > 0 && rgba_len == w * h * 4) {
        CFDataRef data = is_srgb_bgra(image) ? CGDataProviderCopyData(CGImageGetDataProvider(image)) : NULL;
        if (data && (size_t)CFDataGetLength(data) >= stride * (h - 1) + w * 4) {
            copy_bgra(rgba, CFDataGetBytePtr(data), stride, w, h);
            is_copied = true;
        } else {
            CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            is_copied = draw_image(rgba, image, w, h, srgb);
            CGColorSpaceRelease(srgb);
        }
        if (data) CFRelease(data);
    }
    CGImageRelease(image);
    return is_copied;
}

int32_t snapfang_trash(const uint8_t *path, size_t path_len) {
    @autoreleasepool {
        NSURL *file = [NSURL fileURLWithPath:text(path, path_len)];
        return [NSFileManager.defaultManager trashItemAtURL:file resultingItemURL:nil error:nil];
    }
}

static NSData *folder;

void snapfang_ask_folder(const uint8_t *from, size_t from_len) {
    @autoreleasepool {
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.canChooseFiles = NO;
        panel.canChooseDirectories = YES;
        panel.canCreateDirectories = YES;
        panel.message = @"Choose where screenshots and recordings go.";
        panel.prompt = @"Choose";
        panel.directoryURL = [NSURL fileURLWithPath:text(from, from_len) isDirectory:YES];
        if ([panel runModal] == NSModalResponseOK) folder = [panel.URL.absoluteString dataUsingEncoding:NSUTF8StringEncoding];
    }
}

int32_t snapfang_folder(uint8_t *into, size_t into_len) {
    NSData *address = folder;
    folder = nil;
    if (!address || address.length > into_len) return -1;
    [address getBytes:into length:address.length];
    return (int32_t)address.length;
}

int32_t snapfang_copy_png(const uint8_t *png, size_t png_len) {
    @autoreleasepool {
        NSPasteboard *board = NSPasteboard.generalPasteboard;
        [board clearContents];
        return [board setData:[NSData dataWithBytes:png length:png_len] forType:NSPasteboardTypePNG];
    }
}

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

void snapfang_take_keys(int32_t is_on) {
    static bool is_ready;
    if (!is_on) {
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
        if (fits) copy_bgra(rgba, base, stride, w, h);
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

static CGImageRef peeked_image;
// The video that was looked into last, because a handle that is dragged looks into the same one again and again.
static NSURL *peeked_file;
static NSDate *peeked_date;
static AVAssetImageGenerator *peeker;
static double peeked_seconds;
static bool is_peeked_large;

void snapfang_video_peek_end(void) {
    drop_picture(&peeked_image);
    peeked_file = nil, peeked_date = nil, peeker = nil;
}

int32_t snapfang_video_peek_take(const uint8_t *path, size_t path_len, double at, int32_t max_side,
                                 int32_t *out_w, int32_t *out_h, double *out_seconds, int32_t *out_is_large) {
    @autoreleasepool {
        drop_picture(&peeked_image);
        NSURL *file = [NSURL fileURLWithPath:text(path, path_len)];
        NSDate *date = [NSFileManager.defaultManager attributesOfItemAtPath:file.path error:nil].fileModificationDate;
        if (!date) return 0;
        if (!peeker || ![file isEqual:peeked_file] || ![date isEqual:peeked_date]) {
            snapfang_video_peek_end();
            AVURLAsset *asset = [AVURLAsset URLAssetWithURL:file options:nil];
            double seconds = CMTimeGetSeconds(asset.duration);
            if (!isfinite(seconds) || seconds <= 0) return 0;
            peeked_file = file, peeked_date = date, peeked_seconds = seconds;
            is_peeked_large = false;
            // Sound has no size.
            for (AVAssetTrack *track in asset.tracks) is_peeked_large |= track.naturalSize.width * track.naturalSize.height > 4194304;
            peeker = [AVAssetImageGenerator assetImageGeneratorWithAsset:asset];
            peeker.requestedTimeToleranceBefore = peeker.requestedTimeToleranceAfter = kCMTimeZero;
        }
        peeker.maximumSize = CGSizeMake(max_side, max_side);
        CMTime time = CMTimeMakeWithSeconds(fmax(fmin(at, peeked_seconds - 0.05), 0), 600);
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        __block id picture;
        [peeker generateCGImagesAsynchronouslyForTimes:@[[NSValue valueWithCMTime:time]]
                                     completionHandler:^(CMTime asked, CGImageRef image, CMTime actual, AVAssetImageGeneratorResult result, NSError *error) {
            (void)asked, (void)actual, (void)error;
            if (result == AVAssetImageGeneratorSucceeded) picture = (__bridge id)image;
            dispatch_semaphore_signal(done);
        }];
        if (!wait_for(done) || !picture) {
            snapfang_video_peek_end();
            return 0;
        }
        peeked_image = (CGImageRef)CFBridgingRetain(picture);
        *out_w = (int32_t)CGImageGetWidth(peeked_image);
        *out_h = (int32_t)CGImageGetHeight(peeked_image);
        *out_seconds = peeked_seconds;
        *out_is_large = is_peeked_large;
        return 1;
    }
}

int32_t snapfang_video_peek_copy(uint8_t *rgba, size_t rgba_len) {
    if (!peeked_image) return 0;
    size_t w = CGImageGetWidth(peeked_image), h = CGImageGetHeight(peeked_image);
    // Keeps the colors of the video as they are, because `snapfang_video_frame` does too.
    bool is_copied = rgba && rgba_len > 0 && rgba_len == w * h * 4 && draw_image(rgba, peeked_image, w, h, CGImageGetColorSpace(peeked_image));
    drop_picture(&peeked_image);
    return is_copied;
}

// The tools of Linux find the displays with this.
int32_t snapfang_wayland_desk(int32_t *x, int32_t *y, int32_t *w) {
    (void)x, (void)y, (void)w;
    return 0;
}

// Blood registers keys here. Only Linux needs these.
int32_t snapfang_has_x11_keys(void) { return 0; }

uint32_t snapfang_bind_x11_keys(const uint8_t *keys, size_t keys_len) {
    (void)keys, (void)keys_len;
    return 0;
}

void snapfang_portal_ask_keys(const uint8_t *keys, size_t keys_len) {
    (void)keys, (void)keys_len;
}

void snapfang_portal_change_keys(void) {}

int32_t snapfang_portal_keys(uint8_t *into, size_t into_len) {
    (void)into, (void)into_len;
    return -1;
}

void snapfang_portal_ask_shot(void) {}

int32_t snapfang_portal_shot(uint8_t *into, size_t into_len) {
    (void)into, (void)into_len;
    return 0;
}

void snapfang_portal_ask_screen(const uint8_t *token, size_t token_len) {
    (void)token, (void)token_len;
}

int32_t snapfang_portal_screen(uint8_t *into, size_t into_len) {
    (void)into, (void)into_len;
    return 0;
}

void snapfang_portal_end_screen(void) {}

// The system draws the title bar here.
int32_t snapfang_frame_state(void) { return 0; }

void snapfang_frame_act(int32_t act, int32_t x, int32_t y) {
    (void)act, (void)x, (void)y;
}

int32_t snapfang_can_scroll(void) { return AXIsProcessTrusted(); }

int32_t snapfang_scroll_down(int32_t x, int32_t y, int32_t notches) {
    // Without the permission macOS drops the event and says nothing.
    if (!AXIsProcessTrusted()) return 0;
    CGEventRef event = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 1, -notches * 100);
    if (!event) return 0;
    // The event goes to what is there, and the pointer stays.
    CGEventSetLocation(event, CGPointMake(x, y));
    CGEventPost(kCGHIDEventTap, event);
    CFRelease(event);
    return 1;
}
