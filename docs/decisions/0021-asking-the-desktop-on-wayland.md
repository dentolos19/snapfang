# 0021. Asking the Desktop on Wayland

- Status: Accepted
- Date: 2026-12-30

## Context

0018 left keys on Wayland to the system settings, because many desktops had no portal for them. GNOME has one since 48, and KDE has one too. GNOME also stopped giving screenshots to other tools, so `gnome-screenshot` fails on GNOME 51.

## Decision

Ask `xdg-desktop-portal` for both, over D-Bus in `native/portal_linux.c`. `src/portal.blood` decides when, and what the answers mean.

- **Keys**: Snapfang suggests the default keys through `GlobalShortcuts`. The desktop shows them once, lets the user change them, and keeps them. The settings show what it answered, and never what Snapfang suggested. A refusal is saved, because it would otherwise ask at every start.
- **Screenshots**: GNOME always takes them itself, and so does any desktop without `spectacle` or `grim`. The portal saves a file among the user's pictures, which Snapfang reads and deletes.
- **When It Asks**: GNOME only asks about screenshots for the app that has the focus, and refuses them right away otherwise. So Snapfang asks while its window is open: right after the keys, or before the first capture from the window.
- **Name**: The portal has to know the app, so the connection first registers as `snapfang`, the name of the desktop file.

## Consequences

- D-Bus is no longer optional. Without its headers the build stops, because an app built without it had no tray and nobody noticed. Fedora keeps one header where `package.blood` cannot point to, so `native/dbus` leads there.
- Without an installed desktop file, the portal may refuse or ask again.
- Escape does not cancel a scrolled page from other apps on Wayland. The controls and the key still end it.
- Every frame of a scrolled page is a file that comes and goes among the user's pictures.
