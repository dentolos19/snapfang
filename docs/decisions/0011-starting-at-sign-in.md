# 0011. Starting at Sign-In

- Status: Accepted
- Date: 2026-12-30

## Context

The keys only work while Snapfang runs, so it should be able to start with the system. A window nobody asked for would be in the way then. macOS has `SMAppService` for this, but it needs native code and passes no arguments, so Snapfang could not tell such a start from one by the user.

## Decision

Add the command `snapfang tray`, which shows only the tray icon, and let each system run it at sign-in. `src/login.blood` writes what the system reads, without native code:

- **macOS**: `~/Library/LaunchAgents/me.dennise.snapfang.plist`.
- **Linux**: `~/.config/autostart/snapfang.desktop`.
- **Windows**: The value `Snapfang` under `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`, set with `reg`.

It is off by default, and only the switch in the settings changes the entry. If that fails, the switch goes back and the window says why.

The tray can load after Snapfang does, so Snapfang waits up to ten seconds for it before it opens the window instead.

## Consequences

- The entry holds the path of the app, so it breaks when the app moves, until the user turns the switch off and on again.
- Turning Snapfang off in the system's own list of login items does not change the switch.
- Deleting the app leaves the entry behind, where it does nothing.
