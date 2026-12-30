# 0012. Taking Over the Keys of the System

- Status: Accepted, with Linux superseded by 0023 on GNOME
- Date: 2026-12-30

## Context

People know the screenshot keys of their system, but the system answers them before any app can. An app that changes the saved settings of the system leaves the user without screenshots once it is closed or deleted.

## Decision

Offer a switch, off by default, that takes the keys only while Snapfang runs. `system_keys` in `src/settings.blood` lists them with what they start. The settings show them with a lock in place of the user's own keys from 0006, which stop working but stay saved for when the switch is off again. Recording the whole screen has no key of the system, so the user keeps their own for it.

- **macOS**: `CGSSetSymbolicHotKeyEnabled` stops macOS from answering `Cmd + Shift + 3`, `4`, and `5`, and Snapfang registers them like its own. The function is not public, but it needs no permission and does not touch the saved settings. AltTab uses it for `Cmd + Tab`.
- **Windows**: `Win + Shift + S` cannot be registered, because Windows holds it. A keyboard hook catches it before Windows does. It runs on its own thread, because every key press waits for it.
- **Linux**: Nothing, because Blood cannot register keys there.

## Consequences

- If Snapfang crashes on macOS, the keys do nothing until it is opened and quit again or the user signs out. Windows gives them back by itself.
- `Ctrl + Cmd + Shift + 3` and `4` on macOS and `Alt + Print Screen` on Windows still belong to the system.
- The hook sees every key press while the switch is on. It only compares them with the list and keeps nothing.
- An update of macOS can remove the function.
