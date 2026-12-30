#!/usr/bin/env bash
# Packages the built `snapfang` for Arch Linux. Ubuntu has `makepkg` too, which refuses to run as root.
source "$(dirname "$0")/../packaging/linux/common.sh"

stage usr/share/licenses/snapfang/LICENSE
cp packaging/linux/PKGBUILD "$TEMP"
(cd "$TEMP" && CARCH=x86_64 PKGEXT=.pkg.tar.zst makepkg --nodeps)
cp "$TEMP"/snapfang-*.pkg.tar.zst dist/snapfang-linux-x64.pkg.tar.zst
