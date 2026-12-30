# 0019. Scrolling Screenshots

- Status: Accepted
- Date: 2026-12-30

## Context

A long page needs several screenshots that the user then has to join by hand. No system has a tool for this that works in every app, and scrolling another app needs a permission on macOS and is not possible on Wayland.

## Decision

Add Scroll as a fifth action. The user drags over the area once, as for a region, and Snapfang looks at it every 180 milliseconds. `Stitcher` in `src/stitch.blood` adds what is new, and `scroll_page` in `src/scroll.blood` decides when the page ends. The result goes the same way as any other screenshot.

- **Scrolling**: The user scrolls, which works everywhere and needs no permission. Auto is a button beside that. `snapfang_scroll_down` sends the wheel on macOS and Windows, and `xdotool` does on X11. The button is hidden where this cannot work, such as on macOS without the Accessibility permission. Snapfang does not ask for that permission, because nobody should need it for a screenshot.
- **Ending**: Auto stops after three frames without news. It does not scroll on after a frame that does not fit, and gives up after three of them, because only the user can find the way back. A page that reaches 16,384 pixels, or a frame that cannot be taken, also ends it and keeps what there is.
- **Controls**: They share the window of the recording controls from 0004, and look for a free place in the corners as well. Escape is a global key while a page is scrolled, because the controls never take the keyboard.
- **Order**: Scroll comes last in `MODES` and its codes last in `ACTIONS`. Saved keys follow the first, and a running Snapfang of another version reads the second. Settings with four keys keep them and get the default for the fifth.

Reading the scroll position of the app through Accessibility was the alternative to comparing pixels. It would need the permission every time, and many apps do not report it.

Ending after a few frames without news, and moving the pointer there and back in one step on Windows, are adapted from [SpatterShot](https://github.com/ahmethacibalgil/spattershot), which has the MIT License.

## Consequences

- Escape does nothing in other apps while a page is scrolled.
- Capture tools on Linux can take a second for each frame, so the user has to scroll slowly there. `gnome-screenshot` may also flash each time.
- `maim` now leaves the pointer out of every screenshot, as the other tools do. It would repeat all over a page.
- On Windows, the page is only seen while the pointer is on its display.
- No test sends a real wheel or captures a real page. The tests run `scroll_page` on made-up pages.
