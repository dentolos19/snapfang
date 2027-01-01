# Releases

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
- `Production`: Drafts `release/vX.Y.Z` for the version in `package.blood`. GitHub creates the tag once the draft is published. Raise the version there and in `packaging/macos/Info.plist` for the next release.
