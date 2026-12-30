#import <AppKit/AppKit.h>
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
