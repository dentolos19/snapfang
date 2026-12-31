<img alt="Snapfang" src="docs/banner.png">

[![Download for macOS and Linux](https://img.shields.io/badge/Download-macOS_and_Linux-ff6a1a?style=flat-square)](https://github.com/dentolos19/snapfang/releases)

---

Snapfang takes screenshots, marks them up, and records the screen on macOS and Linux. Its keys work from any app.

> [!NOTE]
> Only preview builds are available, and they may be unstable.

## Features

- **Capture**: Take the whole screen, a region, or a long page that scrolls.
- **Record**: Record the screen or a region at up to 60 frames per second.
- **Annotate**: Add arrows, boxes, text, and redactions, or crop.
- **Trim**: Cut the start and end off a recording.
- **Tray Icon**: Start or stop anything from the menu bar.
- **Clipboard**: Paste a screenshot right after you take it.

## Installation

Download the file for your system from the [releases](https://github.com/dentolos19/snapfang/releases).

| System                            | File           | How to Install                                  |
| --------------------------------- | -------------- | ----------------------------------------------- |
| macOS (Apple silicon)             | `.dmg`         | Open it and drag Snapfang into Applications.    |
| Debian 13, Ubuntu 24.04, or newer | `.deb`         | `sudo apt install ./snapfang-linux-x64.deb`     |
| Fedora                            | `.rpm`         | `sudo dnf install ./snapfang-linux-x64.rpm`     |
| Arch Linux                        | `.pkg.tar.zst` | `sudo pacman -U snapfang-linux-x64.pkg.tar.zst` |

On macOS, open the app once, then choose **Open Anyway** in System Settings under Privacy & Security.

## Shortcuts

| Action        | Keys               |
| ------------- | ------------------ |
| Region        | `Ctrl + Shift + 1` |
| Screen        | `Ctrl + Shift + 2` |
| Record        | `Ctrl + Shift + 3` |
| Record Region | `Ctrl + Shift + 4` |
| Scroll        | `Ctrl + Shift + 5` |

KDE Plasma uses `Ctrl + Alt` instead. You can change the keys in the settings. See the [Usage Guide](docs/guides/usage.md) for everything else.

## Development

You need:

- [Blood](https://github.com/anomalyco/blood) and a C compiler
- [Just](https://just.systems)

```sh
just setup
just start
```

Linux needs a few more packages. See [Local Development](docs/guides/development.md).

## Documentation

- [Usage Guide](docs/guides/usage.md)
- [Local Development](docs/guides/development.md)
- [Releases](docs/guides/releases.md)
- [Agent Instructions](AGENTS.md)

## License

Licensed under the [MIT License](LICENSE).
