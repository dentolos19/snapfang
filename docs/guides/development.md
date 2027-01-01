# Local Development

## System Requirements

- **macOS**: Screen Recording permission for the app or terminal that starts Snapfang, and Accessibility permission only for **Auto** in Scroll
- **Linux, Screenshots**: Nothing more on GNOME with Wayland, which asks you once whether to allow them. Otherwise `spectacle`, `grim` (Wayland), `gnome-screenshot` (X11), or `maim` (X11)
- **Linux, Recording**: On GNOME and KDE Plasma with Wayland, GStreamer with its PipeWire, OpenH264, Good, and Bad plugins, which Fedora comes with on GNOME. The desktop asks you which screen to share, and can remember it. Otherwise `gpu-screen-recorder`, `wf-recorder` (other desktops with Wayland), or `ffmpeg` (X11)
- **Linux, Playing and Trimming**: `ffmpeg`
- **Linux, Clipboard**: `wl-clipboard` (Wayland) or `xclip` (X11)
- **Linux, Scrolling by Itself**: `xdotool` (X11)
- **Linux, Keys**: `libX11`, which every desktop with X11 has
- **Linux, Changing the Folder**: `xdg-desktop-portal`, which most desktops have
- **Linux, Deleting Files**: `gio`, which most desktops have
- **Linux, Tray**: On GNOME, the AppIndicator extension
- **Linux, Building**: Clang 19 or newer, a Vulkan driver, [`wgpu-native`](https://github.com/gfx-rs/wgpu-native) 29 in `/usr/local`, and the development packages in [`action.yml`](../../.github/actions/setup/action.yml). Without them the app builds but cannot open a window

## Building

Build a standalone `snapfang` binary.

```sh
just build
```

## Packaging

Build the installers and the archive for the system you are on into `dist/`.

```sh
just package
```

It needs [uv](https://docs.astral.sh/uv). Linux also needs `dpkg-deb`, `rpmbuild`, `makepkg`, and `bsdtar`, which the [app build](../../.github/workflows/build.yml) installs on Ubuntu.

## Installation

Build the app and install it for the current user, which needs [uv](https://docs.astral.sh/uv). To update, quit Snapfang and run it again.

```sh
just install
```

The `snapfang` command goes to `~/.local/bin`, and on macOS the app goes to `/Applications`.

On macOS, the first run creates a certificate in your login keychain that signs the app, so macOS keeps the Screen Recording permission after an update. If Snapfang is on in the settings but still cannot capture, run `tccutil reset ScreenCapture me.dennise.snapfang` and give the permission again.
