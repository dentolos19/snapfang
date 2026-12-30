# 0025. KDE Plasma

- Status: Accepted
- Date: 2026-12-30

## Context

Keys, screenshots, and the tray already worked on Plasma through 0004 and 0021, but nobody had tried them there. Recording needed `gpu-screen-recorder`, because Plasma lacks the protocol of `wf-recorder`, like GNOME. 0024 read the displays from GNOME itself, so it could not work anywhere else.

## Decision

Record on Plasma the way 0024 does on GNOME, and keep one path for both.

- **Displays**: Their places and sizes come from Wayland (`xdg-output`), which both desktops have, in place of GNOME's own interface.
- **Scale**: With several scales, GNOME draws a screenshot of all displays at the largest one, and Plasma rounds that up. The width of the screenshot tells which it was.
- **Size**: The recorder is told the size of the screen. Plasma lets it choose the size of a virtual screen, and it chose the smallest.
- **Shared Areas**: Plasma can also share an area, without its place. That records as it is, but Snapfang asks again the next time.
- **Keys**: Snapfang suggests `Ctrl + Alt` with a digit. With Shift, Plasma looks for the sign above the digit, so `Ctrl + Shift + 1` never arrives.
- **Picker**: It asks for the full screen before it opens. Plasma applies the change with the next picture, and a window that already had the size of the screen drew none.

## Consequences

- Plasma 6.8 was tested in a container with virtual screens, at 100% and 167% and with two screens. No real monitor was.
- The screenshot keys of Plasma stay with Plasma, unlike those of GNOME in 0023.
- Other Wayland desktops still need one of the two tools.
