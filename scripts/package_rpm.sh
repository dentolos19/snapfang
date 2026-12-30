#!/usr/bin/env bash
# Packages the built `snapfang` for Fedora and other systems with RPM.
source "$(dirname "$0")/../packaging/linux/common.sh"

stage usr/share/licenses/snapfang/LICENSE
rpmbuild -bb --target x86_64 --define "_topdir $TEMP/rpm" packaging/linux/snapfang.spec
cp "$TEMP"/rpm/RPMS/x86_64/snapfang-*.rpm dist/snapfang-linux-x64.rpm
