#!/usr/bin/env bash
# Packages the built `snapfang` for Debian and Ubuntu.
source "$(dirname "$0")/../packaging/linux/common.sh"

stage usr/share/doc/snapfang/copyright
mkdir "$STAGE/DEBIAN"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: snapfang
Version: $VERSION-$RELEASE
Architecture: amd64
Maintainer: dentolos19 <dentolos19@users.noreply.github.com>
Section: graphics
Priority: optional
Homepage: https://github.com/dentolos19/snapfang
Depends: libc6 (>= 2.38), libdbus-1-3, libfontconfig1, libfreetype6, libgcc-s1, libharfbuzz0b, libvulkan1, libwayland-client0, libxcb-randr0, libxcb1, libxkbcommon0
Recommends: ffmpeg, gnome-screenshot | grim | maim | kde-spectacle, libglib2.0-bin, mesa-vulkan-drivers, wl-clipboard, xclip
Suggests: gpu-screen-recorder, gstreamer1.0-pipewire, gstreamer1.0-plugins-bad, gstreamer1.0-plugins-good, gstreamer1.0-tools, wf-recorder, xdotool
Description: Take screenshots, mark them up, and record the screen
 Snapfang stays in the tray, copies every screenshot right away, and saves
 everything to one folder.
EOF
dpkg-deb --build --root-owner-group "$STAGE" dist/snapfang-linux-x64.deb
