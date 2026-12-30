# 0018. Keys on Linux with X11

- Status: Accepted, with the commands on Wayland superseded by 0021
- Date: 2026-12-30

## Context

Blood cannot register keys on Linux, so 0002 and 0006 left them to the system settings there. X11 lets any app ask for a key with `XGrabKey`. Wayland does not, and its portal for keys is missing on many desktops.

## Decision

Take the user's own keys of 0006 with `XGrabKey` in `native/tray_linux.c`, and keep showing the commands on Wayland. `State.has_keys` holds which of the two it is, and is set once at the start.

- **Loading**: `libX11` is opened with `dlopen` when Snapfang starts. Linking it would add a dependency to every package and stop the app on systems that only have Wayland. Without the library or a display, Snapfang shows the commands.
- **Numbers**: A key is saved as its KeySym, because Blood gives the character and not the place of the key. For Latin-1 characters both are the same number. Older versions saved numbers of macOS on Linux, so a file with one below `0x20` gets the default keys.
- **Conflicts**: X11 reports a key that another app has as an error some time after the request. Snapfang waits for it after each key, gives back what it got of that key, and shows that it is taken.
- **Locks**: X11 treats Caps Lock and Num Lock as part of the keys, so each key is taken four times.
- **Waiting**: A thread sleeps until a key arrives and hands its code to `TraySys.poll`, like the hook of 0012. A key that is held repeats on X11 and only counts once, or it would stop the recording it has just started.

Loading the library by hand is adapted from [SpatterShot](https://github.com/ahmethacibalgil/spattershot), which has the MIT License.

## Consequences

- A hidden window looks for keys every 16 instead of 100 milliseconds on X11.
- While another app holds the keyboard, such as an open menu, X11 gives the keys to no one else.
- When the keyboard layout changes, the keys stay at their old place until Snapfang starts again or a setting changes.
- Alt with a letter or digit needs Ctrl or Super as well, because Blood reports it as text. Characters outside Latin-1 are refused.
- There is no switch for the keys of the system from 0012, because Linux desktops do not share a set of them.
