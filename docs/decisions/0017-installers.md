# 0017. Installers for Each System

- Status: Accepted
- Date: 2026-12-30

## Context

The canary release only had archives. Users had to find a place for the app themselves, and got no menu entry, no uninstaller, and on Linux no list of what the app needs.

## Decision

Build what each system expects, with its own tools, from the scripts in `scripts/package_*` and the files in `packaging/`. The archives stay as the version that needs no installation.

- **macOS**: A disk image with the app and a link to Applications, made with `hdiutil`.
- **Windows**: An Inno Setup installer, which the build machine already has. It installs for the current user, so it needs no administrator, and offers to install for everyone. MSIX was ruled out because Windows only installs it with a trusted certificate.
- **Linux**: `.deb`, `.rpm`, and Arch Linux packages, made with `dpkg-deb`, `rpmbuild`, and `makepkg`. Ubuntu has all three, so no other system or container is needed. They share one list of files in `packaging/linux/common.sh`. Flatpak and AppImage were left out, because Snapfang starts the capture tools of the system.

The version comes from `package.blood`. The Linux packages add the number of the workflow run, so package managers see that a canary build is newer.

The setup follows [SpatterShot](https://github.com/ahmethacibalgil/spattershot), whose license is in `packaging/NOTICE`.

## Consequences

- Without a paid Apple Developer ID and a Windows certificate, Gatekeeper and SmartScreen still warn about downloaded builds. Installers do not change that.
- The disk image holds an app without a certificate, so macOS asks for the Screen Recording permission again after an update. `just install-app` avoids this, see [0009](0009-signing-certificate.md).
- The Windows installer and uninstaller ask the user to quit Snapfang first, because closing the window keeps it in the tray. They find it by the window class `SnapfangTray` in `native/tray_win.c`, so both have to change together.
- The Windows uninstaller also removes the entry for starting at sign-in. On macOS and Linux that entry stays behind, see [0011](0011-starting-at-sign-in.md).
- A new library in the Linux build has to be added to `scripts/package_deb.sh` and `packaging/linux/PKGBUILD`. RPM finds it by itself.
- `macos/Info.plist` has its own version, which has to change together with `package.blood`.
