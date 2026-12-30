# 0006. Settings and Keys of the User's Own

- Status: Accepted, with the missing keys on Linux with X11 superseded by 0018
- Date: 2026-12-30

## Context

The keys of 0002 were fixed, so another app could take them for good. Whether the window hides, opens, and copies was fixed too.

## Decision

Keep the settings in one JSON file, `snapfang/settings.json`, in the folder Blood gives for settings: `~/.config` on macOS and Linux, and `%APPDATA%` on Windows. macOS apps usually use `~/Library/Application Support`, but one rule from the standard library is less to maintain. A file that is missing or damaged means the defaults.

A key is saved as the number the system gives it, with the name to show for it. On macOS that number comes from the key press itself, because it stands for a place on the keyboard and a table would be wrong on every layout but one. On Windows it follows from the letter or digit. Other Windows keys, such as punctuation, change with the layout and are refused.

`Ctrl + Shift` with a number stays the default.

## Consequences

- The file only fits the system it was written on.
- Linux shows the commands instead of keys, because Blood still cannot register keys there.
