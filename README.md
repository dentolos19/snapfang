<img alt="Snapfang" src="banner.png">

---

Snapfang takes screenshots, marks them up, and records the screen on macOS and Linux. It looks and works the same on both, and its keys work from any app.

It is written in [Blood](https://github.com/anomalyco/blood) and uses the capture tools each system already has, so pictures and videos keep the full resolution of the screen.

## Features

- **Region**: Freezes the screen and captures the part you drag over.
- **Screen**: Captures the whole display your pointer is on.
- **Record**: Records the whole display at up to 60 frames per second.
- **Record Region**: Records only the part you drag over.
- **Scroll**: Takes a page that is taller than the screen. Drag over it and scroll down, and Snapfang joins what goes by into one screenshot. It can also scroll by itself.
- **Tray Icon**: Starts every action and stops a recording from the menu bar or system tray. Closing the window keeps Snapfang there.
- **Recording Controls**: A small floating window with the time and a Stop button that does not show up in the video.
- **Annotation**: Arrows, boxes, pen, text, solid redaction, and crop, with undo. Select a mark again to move, recolor, or delete it.
- **Playback**: Plays a recording right in the window, and only the part you keep.
- **Trimming**: Cuts the start and end off a recording and keeps the original.
- **Filmstrip**: Keeps the last eight screenshots and recordings open, so you can go back to one.
- **Deleting**: Takes a screenshot or recording out of the app and moves its file to the Trash.
- **Settings**: Choose your own keys, whether Snapfang takes over the screenshot keys of the system, whether the window hides while you select a region, whether a pop-up shows after a capture, whether every screenshot is saved, the folder for files, and whether Snapfang starts in the tray when you sign in. After moving the app, turn that last one off and on again.
- **Output**: Copies every screenshot to the clipboard right away, and saves it when you press Save, or always if you turn that on in the settings. Recordings are always saved. Files go to `Pictures/Snapfang` or a folder you choose. A small pop-up opens the editor when you click it.

## Shortcuts

| Action        | Keys               | Command                  |
| ------------- | ------------------ | ------------------------ |
| Region        | `Ctrl + Shift + 1` | `snapfang region`        |
| Screen        | `Ctrl + Shift + 2` | `snapfang screen`        |
| Record        | `Ctrl + Shift + 3` | `snapfang record`        |
| Record Region | `Ctrl + Shift + 4` | `snapfang record-region` |
| Scroll        | `Ctrl + Shift + 5` | `snapfang scroll`        |

These are the default keys, and you can change them in the settings. On KDE Plasma they start with `Ctrl + Alt` instead. They work while Snapfang is open or in the tray. On Linux with Wayland, your desktop asks whether Snapfang may have them the first time you open it, and **Change Keys** in the settings leads back there. Desktops that cannot do this show commands to bind in the system settings instead. The key or command of either recording also stops the one that runs, and the one of Scroll finishes the page. `Escape` cancels a page.

On macOS, Snapfang can also take over the screenshot keys of the system. Turn that on in the settings. They then replace your own keys for the same actions, and you cannot change them. Everything goes back when you turn it off, and the system also gets its keys back when you quit Snapfang.

| Keys              | Action         |
| ----------------- | -------------- |
| `Cmd + Shift + 3` | Capture Screen |
| `Cmd + Shift + 4` | Capture Region |
| `Cmd + Shift + 5` | Record Region  |

On GNOME and KDE Plasma, the same switch hands the desktop's own screenshot keys to Snapfang, whichever they are:

| Key in GNOME                      | Key in KDE Plasma (Spectacle)             | Action         |
| --------------------------------- | ----------------------------------------- | -------------- |
| Take a screenshot interactively   | Launch or Capture Rectangular Region      | Capture Region |
| Take a screenshot                 | Capture Entire Desktop or Current Monitor | Capture Screen |
| Record a screencast interactively | Start/Stop Region Recording               | Record Region  |
| None                              | Start/Stop Screen Recording               | Record Screen  |

The settings show them with a lock in place of your own keys, which keep working too. The keys of the desktop also start Snapfang when it is closed, so they stay until you turn the switch off, and then go back to what they were. Turn it off before you remove Snapfang, and off and on again after you move it. The keys for a window stay with the desktop.

While you take a page, scroll by less than the height of the area at a time. When Snapfang loses its place, it asks you to scroll back a little. **Auto** scrolls for you and stops at the end of the page. On macOS, first turn on Snapfang in System Settings under Privacy & Security > Accessibility. On Linux, it needs X11 and `xdotool`. Without **Auto**, Scroll needs nothing more than a screenshot does.

In the window, press `S`, `A`, `B`, `P`, `T`, `R`, or `C` for Select, Arrow, Box, Pen, Text, Redact, or Crop. `Cmd + ,` opens the settings and `Cmd + Delete` deletes the open screenshot or recording, with `Ctrl` instead of `Cmd` on Linux. Right-click a screenshot, a recording, a mark, or a capture button to see what you can do with it.

## Tech Stack

- [Blood](https://github.com/anomalyco/blood) 0.0.26 for the app, its interface, and its tests.
- [FFmpeg](https://ffmpeg.org) for recording on Linux with X11, and for playing and trimming on Linux.

## Getting Started

### Prerequisites

- [Blood](https://github.com/anomalyco/blood) and a C compiler
- [just](https://just.systems)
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
- **Linux, Building**: Clang 19 or newer, a Vulkan driver, [`wgpu-native`](https://github.com/gfx-rs/wgpu-native) 29 in `/usr/local`, and the development packages in [`action.yml`](.github/actions/setup/action.yml). Without them the app builds but cannot open a window

### Setup

1. Install the pinned Blood toolchain and packages.

   ```sh
   just setup
   ```

2. Start the app.

   ```sh
   just start
   ```

3. Build a standalone `snapfang` binary.

   ```sh
   just build
   ```

### Releases

The [releases](https://github.com/dentolos19/snapfang/releases) have builds for macOS on Apple silicon and Linux on x64. To update, install the newer file over the old one.

| System         | File                             | How to Install                                  |
| -------------- | -------------------------------- | ----------------------------------------------- |
| macOS          | `snapfang-macos-arm64.dmg`       | Open it and drag Snapfang into Applications     |
| Debian, Ubuntu | `snapfang-linux-x64.deb`         | `sudo apt install ./snapfang-linux-x64.deb`     |
| Fedora         | `snapfang-linux-x64.rpm`         | `sudo dnf install ./snapfang-linux-x64.rpm`     |
| Arch Linux     | `snapfang-linux-x64.pkg.tar.zst` | `sudo pacman -U snapfang-linux-x64.pkg.tar.zst` |

The Linux packages need Ubuntu 24.04, Debian 13, or newer. The `.zip` and `.tar.gz` files hold the same app without an installer.

The builds are not signed with a paid certificate, so macOS warns about them. Open the app once, then choose **Open Anyway** in System Settings under Privacy & Security.

The `App Build` workflow makes them. Every push to `main` runs it with `Preview`, and it can be run by hand with either environment:

- `Preview`: Replaces the [preview release](https://github.com/dentolos19/snapfang/releases/tag/release/preview), which may be unstable.
- `Production`: Drafts `release/vX.Y.Z` for the version in `package.blood`. GitHub creates the tag once the draft is published. Raise the version there and in `macos/Info.plist` for the next release.

### Packaging

Build the installers and the archive for the system you are on into `dist/`.

```sh
just package
```

Linux needs `dpkg-deb`, `rpmbuild`, `makepkg`, and `bsdtar`, which the [app build](.github/workflows/build.yml) installs on Ubuntu.

### Installation

Build the app and install it for the current user. To update, quit Snapfang and run it again.

```sh
just install
```

The `snapfang` command goes to `~/.local/bin`, and on macOS the app goes to `/Applications`.

On macOS, the first run creates a certificate in your login keychain that signs the app, so macOS keeps the Screen Recording permission after an update. If Snapfang is on in the settings but still cannot capture, run `tccutil reset ScreenCapture me.dennise.snapfang` and give the permission again.

## Documentation

- [Agent Instructions](AGENTS.md)
- [Product Specifications](PRODUCT.md)
- [Design System](DESIGN.md)
- [Documentation Guidelines](docs/README.md)

## License

Licensed under the [MIT License](LICENSE).
