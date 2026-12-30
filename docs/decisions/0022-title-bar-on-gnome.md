# 0022. Title Bar on GNOME

- Status: Accepted
- Date: 2026-12-30

## Context

GNOME draws no title bars on Wayland and expects apps to do it. Blood does not do that yet ([#1901](https://github.com/anomalyco/blood/issues/1901)), so the window could not be moved, maximized, or closed with the mouse.

## Decision

Let the bar of the window take the place of the title bar where the desktop draws none. `src/frame.blood` holds what it looks like and does, and `native/frame_linux.c` asks the compositor.

Blood does not give out the objects of Wayland that this needs. `native/frame_linux.c` therefore defines `wl_proxy_add_listener` itself, notes the objects of the main window as Blood passes them, and hands every call on to libwayland. Changing Blood's package was the alternative, and would have to be repeated with every update.

## Consequences

- The three buttons always show, also when the settings of GNOME hide some for other apps.
- The window has square corners and no shadow, and the pointer over a corner shows only one direction.
- Wayland cannot raise a window or bring back a minimized one, so Show Snapfang closes it and opens it again there, in the middle of the display.
- An update of Blood can break this. When Blood draws title bars, `native/frame_linux.c` and `src/frame.blood` can go.
