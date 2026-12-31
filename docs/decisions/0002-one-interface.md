# 0002. One Interface on Every System

- Status: Accepted, with the missing tray superseded by 0004, the fixed keys by 0006, the missing keys on Linux by 0018 and 0021, the title bar on GNOME by 0022, and the fixed folder by 0028
- Date: 2026-12-29

## Context

Every system has its own region picker, its own save dialog, and its own set of capture modes. Using them made the app feel different on each system, and some modes were missing on some of them.

## Decision

Capture the whole display on every system and pick the region in a window of our own. Offer only what works everywhere: Region, Screen, and Record. Save to `Pictures/Snapfang` without a dialog.

The keys are `Ctrl + Shift + 1`, `2`, and `3` on macOS and Windows. `Ctrl + Alt` was ruled out because it types characters on many European keyboards, and `Cmd + Shift` with a number belongs to macOS.

## Consequences

- There is no single-window capture. Region covers it.
- Blood cannot register keys on Linux. Desktop settings can bind keys to the commands instead.
- The keys need the app to be running, and there is no tray icon to keep it out of the way.
