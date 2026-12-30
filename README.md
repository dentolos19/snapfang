<img alt="Snapfang" src="banner.png">

---

Snapfang takes screenshots, marks them up, and records the screen on macOS, Windows, and Linux. It looks and works the same on each of them, and its keys work from any app.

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
- **Deleting**: Takes a screenshot or recording out of the app and moves its file to the Trash or Recycle Bin.
- **Settings**: Choose your own keys, whether Snapfang takes over the screenshot keys of the system, whether the window hides while you select a region, whether a pop-up shows after a capture, and whether Snapfang starts in the tray when you sign in. After moving the app, turn that last one off and on again.
- **Output**: Copies every screenshot to the clipboard right away, and saves to `Pictures/Snapfang`. A small pop-up opens the editor when you click it.

## Shortcuts

| Action        | Keys               | Command                  |
| ------------- | ------------------ | ------------------------ |
| Region        | `Ctrl + Shift + 1` | `snapfang region`        |
| Screen        | `Ctrl + Shift + 2` | `snapfang screen`        |
| Record        | `Ctrl + Shift + 3` | `snapfang record`        |
| Record Region | `Ctrl + Shift + 4` | `snapfang record-region` |
| Scroll        | `Ctrl + Shift + 5` | `snapfang scroll`        |

These are the default keys, and you can change them in the settings. They work while Snapfang is open or in the tray. On Linux with Wayland, bind your own keys to the commands in the system settings instead. The key or command of either recording also stops the one that runs, and the one of Scroll finishes the page. `Escape` cancels a page.

On macOS and Windows, Snapfang can also take over the screenshot keys of the system. Turn that on in the settings. They then replace your own keys for the same actions, and you cannot change them. Everything goes back when you turn it off, and the system also gets its keys back when you quit Snapfang.

| System  | Keys                              | Action         |
| ------- | --------------------------------- | -------------- |
| macOS   | `Cmd + Shift + 3`                 | Capture Screen |
| macOS   | `Cmd + Shift + 4`                 | Capture Region |
| macOS   | `Cmd + Shift + 5`                 | Record Region  |
| Windows | `Print Screen`, `Win + Shift + S` | Capture Region |
| Windows | `Win + Print Screen`              | Capture Screen |
| Windows | `Win + Shift + R`                 | Record Region  |

While you take a page, scroll by less than the height of the area at a time. When Snapfang loses its place, it asks you to scroll back a little. **Auto** scrolls for you and stops at the end of the page. It works right away on Windows. On macOS, first turn on Snapfang in System Settings under Privacy & Security > Accessibility. On Linux, it needs X11 and `xdotool`. Without **Auto**, Scroll needs nothing more than a screenshot does.

In the window, press `S`, `A`, `B`, `P`, `T`, `R`, or `C` for Select, Arrow, Box, Pen, Text, Redact, or Crop. `Cmd + ,` opens the settings and `Cmd + Delete` deletes the open screenshot or recording, with `Ctrl` instead of `Cmd` on Windows and Linux. Right-click a screenshot, a recording, a mark, or a capture button to see what you can do with it.

## Tech Stack

- [Blood](https://github.com/anomalyco/blood) 0.0.26 for the app, its interface, and its tests.
- Windows Media Foundation for recording, playing, and trimming on Windows.
- [FFmpeg](https://ffmpeg.org) for recording on Linux with X11, and for playing and trimming on Linux.

## Getting Started

### Prerequisites

- [Blood](https://github.com/anomalyco/blood) and a C compiler, and on Windows exactly Blood 0.0.26
- [just](https://just.systems)
- **macOS**: Screen Recording permission for the app or terminal that starts Snapfang, and Accessibility permission only for **Auto** in Scroll
- **Windows**: Windows 10 or 11 with Media Foundation (included by default outside N editions), and [Git](https://git-scm.com) with its `sh` on `PATH` for `just`
- **Linux, Screenshots**: `spectacle`, `gnome-screenshot`, `grim`, or `maim`
- **Linux, Recording**: `gpu-screen-recorder`, `wf-recorder` (Wayland), or `ffmpeg` (X11)
- **Linux, Playing and Trimming**: `ffmpeg`
- **Linux, Clipboard**: `wl-clipboard` (Wayland) or `xclip` (X11)
- **Linux, Scrolling by Itself**: `xdotool` (X11)
- **Linux, Keys**: `libX11`, which every desktop with X11 has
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

### Canary Builds

The [canary release](https://github.com/dentolos19/snapfang/releases/tag/canary) has the latest build for macOS on Apple silicon, and for Windows and Linux on x64. Run the `Canary Build` workflow to replace it. To update, install the newer file over the old one.

| System         | File                             | How to Install                                  |
| -------------- | -------------------------------- | ----------------------------------------------- |
| macOS          | `snapfang-macos-arm64.dmg`       | Open it and drag Snapfang into Applications     |
| Windows        | `snapfang-windows-x64-setup.exe` | Run it, no administrator needed                 |
| Debian, Ubuntu | `snapfang-linux-x64.deb`         | `sudo apt install ./snapfang-linux-x64.deb`     |
| Fedora         | `snapfang-linux-x64.rpm`         | `sudo dnf install ./snapfang-linux-x64.rpm`     |
| Arch Linux     | `snapfang-linux-x64.pkg.tar.zst` | `sudo pacman -U snapfang-linux-x64.pkg.tar.zst` |

The Linux packages need Ubuntu 24.04, Debian 13, or newer. The `.zip` and `.tar.gz` files hold the same app without an installer. On Windows, unpack both files into one folder.

The builds are not signed with paid certificates, so macOS and Windows warn about them. On macOS, open the app once, then choose **Open Anyway** in System Settings under Privacy & Security. On Windows, choose **More info**, then **Run anyway**.

### Installation

Build the app and install it for the current user. To update, quit Snapfang and run it again.

```sh
just install
```

| System  | App                                | Command                 |
| ------- | ---------------------------------- | ----------------------- |
| macOS   | `/Applications/Snapfang.app`       | `~/.local/bin/snapfang` |
| Windows | `%LOCALAPPDATA%\Programs\Snapfang` | None                    |
| Linux   | `~/.local/bin/snapfang`            | `~/.local/bin/snapfang` |

On macOS, the first run creates a certificate in your login keychain that signs the app, so macOS keeps the Screen Recording permission after an update. If Snapfang is on in the settings but still cannot capture, run `tccutil reset ScreenCapture me.dennise.snapfang` and give the permission again.

## Documentation

- [Agent Instructions](AGENTS.md)
- [Product Specifications](PRODUCT.md)
- [Design System](DESIGN.md)
- [Documentation Guidelines](docs/README.md)

## License

Licensed under the [MIT License](LICENSE).
