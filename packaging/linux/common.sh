# shellcheck shell=bash
# What the Linux packages share. The scripts read this file with `source`.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."

VERSION=$(sed -n 's/^ *version: "\(.*\)"$/\1/p' package.blood)
# Lets package managers see that a preview build is newer when the version is the same.
RELEASE=${GITHUB_RUN_NUMBER:-1}
export VERSION RELEASE

TEMP=$(mktemp -d)
trap 'rm -rf "$TEMP"' EXIT
export STAGE="$TEMP/stage"

# Puts every installed file into $STAGE. Debian keeps the license somewhere else, so its path is the argument.
stage() {
    install -D -m 755 snapfang "$STAGE/usr/bin/snapfang"
    install -D -m 644 packaging/linux/snapfang.desktop -t "$STAGE/usr/share/applications"
    install -D -m 644 packaging/linux/me.dennise.snapfang.metainfo.xml -t "$STAGE/usr/share/metainfo"
    install -D -m 644 icon.svg "$STAGE/usr/share/icons/hicolor/scalable/apps/snapfang.svg"
    install -D -m 644 LICENSE "$STAGE/$1"
    mkdir -p dist
}
