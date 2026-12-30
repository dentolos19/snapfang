# 0013. A Notification After a Capture

- Status: Accepted
- Date: 2026-12-30

## Context

The window opened after each capture and covered what the user was doing. Most screenshots are only pasted somewhere.

## Decision

Copy every screenshot right away and show a small window of our own for five seconds. A click on it opens the editor. The notifications of the system would look different everywhere, need a permission on macOS, and stay in a list afterwards.

This replaces the settings that opened the window after a capture and copied screenshots. One switch turns the notification off, and then a screenshot is only copied.

## Consequences

- Each screenshot replaces what was on the clipboard.
- Without a tray, a window that was open comes back after the notification, and a Snapfang that a command started quits.
- GNOME on Wayland picks its own place for the notification.
