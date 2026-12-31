# Product Specifications

## Purpose

Capture whatever is on the screen, mark it up, and share it, in the same way on every desktop system.

## Users

People who explain things with pictures and short videos, and who switch between macOS and Linux.

## Core Features

- **Five Actions**: Region, Screen, Record, Record Region, and Scroll. Each has a button, a line in the tray menu, a key that works from any app, and a command.
- **Always in Reach**: The app stays in the tray when its window closes. A recording or a scrolled page ends from the tray, the floating controls, the key, or the command.
- **Out of the Way**: A screenshot is copied right away. A small pop-up leads to the editor for a few seconds, and nothing else opens.
- **Full Quality**: Screenshots keep every pixel of the display. Videos keep its resolution, at up to 60 frames per second.
- **Scrolling Screenshots**: A page that is taller than the display becomes one screenshot while the user scrolls it, with no extra permission. Snapfang can also scroll it by itself until it ends.
- **Annotation**: Arrow, box, pen, text, redact, and crop in six colors. A mark can be selected again to move, recolor, or delete it.
- **Playback**: A recording plays in the window, between the two ends of its trim.
- **Trimming**: The start and end of a recording can be cut off. The original stays.
- **Filmstrip**: The last eight screenshots and recordings stay open until the app quits.
- **Deleting**: What is in the filmstrip can be deleted together with its file, which goes to the Trash.
- **Settings**: The keys, whether Snapfang takes over the screenshot keys of the system, whether the window hides while a region is selected, whether a pop-up shows after a capture, whether every screenshot is saved, where files go, and whether Snapfang starts when the user signs in.
- **One Place for Files**: Everything is saved to one folder with the date and time as its name. It is `Pictures/Snapfang` unless the user chooses another. Recordings are always saved, and screenshots on request or every time.

## Scope

- Captures and recordings show the display the pointer is on.
- With several displays, Linux captures and recordings contain all of them. On GNOME and KDE Plasma with Wayland, a recording shows the one that the user shares.
- Linux cannot hide a window from recorders. The controls appear there only when they fit outside the recorded region, and otherwise the tray stops the recording.
- A scrolled page goes straight down and is at most 16,384 pixels high. Pages with videos or other moving parts may not join.
- Snapfang scrolls by itself on macOS with the Accessibility permission, and on Linux with X11 and `xdotool`. Elsewhere only the user scrolls.
- On Linux with X11, the keys work like on macOS. With Wayland, the desktop asks the user about them and is where they change. Desktops without a portal for keys leave them to the system settings. Only GNOME and KDE Plasma have screenshot keys that Snapfang can take over.

### Out of Scope

- Windows. See [0020](docs/decisions/0020-without-windows.md).
- Recording sound or the camera, and pausing a recording.
- Editing videos beyond trimming them.
- Browsing or deleting files from earlier launches. They are in the folder for files.
- Uploading, accounts, and sharing links.
