# 0026. Taking Over the Keys of KDE

- Status: Accepted
- Date: 2026-12-30

## Context

0025 left the screenshot keys of Plasma with Plasma, and 0023 has a switch only for GNOME. On Plasma the keys belong to Spectacle. Its portal gives other keys to apps, but never those.

## Decision

Offer the same switch on Plasma, and move the keys the way its system settings do: `src/kde.blood` asks the service `org.kde.kglobalaccel` through `busctl`. What the keys were stays in Snapfang's settings, and turning the switch off writes it back. If a step fails, everything goes back right away.

- **One File**: `~/.local/share/kglobalaccel/snapfang-keys.desktop` has an action for each mode, with the path of the app. Plasma starts it from there, also when Snapfang is closed.
- **Registering**: Plasma reads the file when an unknown action of it is registered, so Snapfang registers one without a name and removes it. An action of the file itself would be there twice, and its key would do nothing.
- **Every Key**: Spectacle has several keys for some actions, and all of them move. The settings show the shortest one.
- **Own Setting**: The switch and the saved keys are apart from those of GNOME, because one home folder can have both desktops.
- **Program**: `busctl` comes with systemd. Without it, Snapfang does not offer the switch.

## Consequences

- Removing Snapfang with the switch on leaves keys that do nothing, and moving it needs the switch off and on again, as in 0023.
- If the settings of Snapfang are lost, Spectacle gets its default keys back, not the ones that the user chose.
- The keys for a window stay with Spectacle, because Snapfang has no such action.
- Plasma 6.8 was tested in a container. Plasma 5 was not.
