# 0004. A Tray Icon in Native Code

- Status: Accepted, with the limit to the first graphics card superseded by 0010
- Date: 2026-12-29

## Context

A recording needs a way to stop that is always in reach and never in the video, and the keys only work while the app runs. Blood 0.0.26 has windows that recorders cannot see, but no tray.

## Decision

Write the tray in C and Objective-C in `native`, one file for each system, behind the six functions of `tray.h`. The menu, its labels, and what they do stay in `src/tray.blood`, so the systems cannot drift apart. The alternatives were a helper program for each system, which is one more thing to install, and waiting for Blood.

Closing the window leaves the app in the tray. Where there is no tray, closing still quits.

Only one Snapfang runs. A second start hands its command to the first one and exits. This replaces the `.recording` file of 0003 and keeps a single icon in the tray.

The controls are a Blood window that is private on macOS and Windows. Linux has no such setting, so the controls only appear there when they fit outside the recorded region.

## Consequences

- The app now has code that Blood does not check. Keep it to what Blood cannot do.
- Building on Linux with a tray needs the D-Bus headers. Without them the app builds, but has no tray and cannot be stopped by a second command.
- GNOME only shows tray icons with the AppIndicator extension.
- Windows records the display of the pointer now, but only on the first graphics card, because that is all `ddagrab` sees.
