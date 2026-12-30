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
        NSImage *image = [NSImage imageWithSystemSymbolName:is_recording ? @"record.circle.fill" : @"viewfinder"
                                   accessibilityDescription:is_recording ? @"Snapfang is recording" : @"Snapfang"];
        if (is_recording) {
            // A template image takes the color of the menu bar, and a recording has to stand out.
            image = [image imageWithSymbolConfiguration:
                [NSImageSymbolConfiguration configurationWithPaletteColors:@[NSColor.whiteColor, NSColor.systemRedColor]]];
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
