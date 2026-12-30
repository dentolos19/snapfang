# 0023. Taking Over the Keys of GNOME

- Status: Accepted
- Date: 2026-12-30

## Context

The switch of 0012 was missing on Linux, because desktops there do not share a set of screenshot keys. GNOME has its own, and gives them to no app: X11 and the portal of 0021 both leave them with GNOME. Only its saved settings can free them.

## Decision

Offer the switch on GNOME, and change its settings with `gsettings`. `src/gnome.blood` clears the keys and adds a custom shortcut for each that runs Snapfang's command, the same way a user would in the system settings. What the keys were stays in Snapfang's settings, and turning the switch off writes it back. If a step fails, everything goes back right away.

- **Lasting**: Unlike on macOS, the keys stay with Snapfang when it closes. A custom shortcut also starts Snapfang, so the keys never do nothing.
- **Own Shortcuts**: Those of the user stay as they are. Snapfang only touches entries that begin with `snapfang-`.
- **Program**: Always `/usr/bin/gsettings`. The one of Homebrew can come first in `PATH`, and writes to a file that GNOME does not read.

## Consequences

- Removing Snapfang with the switch on leaves keys that do nothing, until the user resets them in the settings of GNOME.
- The shortcuts hold the path of the app, so moving it needs the switch off and on again.
- When an action has several keys in GNOME, only the first one starts Snapfang. All of them come back with the switch off.
- The key for a window stays with GNOME, because Snapfang has no such action. Other desktops still have no switch.
