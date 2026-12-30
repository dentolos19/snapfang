#!/usr/bin/env bash
# Packages a built Snapfang.app as a disk image, where the user drags it into Applications.
set -euo pipefail

app=${1:?"Usage: scripts/package_dmg.sh <path to Snapfang.app>"}
output="$(cd "$(dirname "$0")/.." && pwd)/dist/snapfang-macos-arm64.dmg"

stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
ditto "$app" "$stage/Snapfang.app"
ln -s /Applications "$stage/Applications"

mkdir -p "$(dirname "$output")"
hdiutil create -volname Snapfang -srcfolder "$stage" -format UDZO -ov "$output"
