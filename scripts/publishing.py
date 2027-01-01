# /// script
# requires-python = ">=3.13"
# dependencies = []
# ///
"""Installs the built app for the current user, or packages it for others into `dist/`."""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HOME = Path.home()
DIST = Path("dist")
LINUX = Path("packaging/linux")
# A new library in the Linux build has to be added here and to `PKGBUILD`. RPM finds it by itself.
DEBIAN_CONTROL = """\
Package: snapfang
Version: {version}-{release}
Architecture: amd64
Maintainer: dentolos19 <dentolos19@users.noreply.github.com>
Section: graphics
Priority: optional
Homepage: https://github.com/dentolos19/snapfang
Depends: libc6 (>= 2.38), libdbus-1-3, libfontconfig1, libfreetype6, libgcc-s1, libharfbuzz0b, libvulkan1, \
libwayland-client0, libxcb-randr0, libxcb1, libxkbcommon0
Recommends: ffmpeg, gnome-screenshot | grim | maim | kde-spectacle, libglib2.0-bin, mesa-vulkan-drivers, \
wl-clipboard, xclip
Suggests: gpu-screen-recorder, gstreamer1.0-pipewire, gstreamer1.0-plugins-bad, gstreamer1.0-plugins-good, \
gstreamer1.0-tools, wf-recorder, xdotool
Description: Take screenshots, mark them up, and record the screen
 Snapfang stays in the tray, copies every screenshot right away, and saves
 everything to one folder.
"""
CERTIFICATE_CONFIG = """\
[req]
distinguished_name = name
x509_extensions = use
prompt = no
[name]
CN = Snapfang
[use]
basicConstraints = critical,CA:FALSE
keyUsage = critical,digitalSignature
extendedKeyUsage = critical,codeSigning
"""


def install_macos(identity: str) -> None:
    app = Path("/Applications/Snapfang.app")
    bundle(app, identity)
    link = HOME / ".local/bin/snapfang"
    link.parent.mkdir(parents=True, exist_ok=True)
    link.unlink(missing_ok=True)
    link.symlink_to(app / "Contents/MacOS/snapfang")


def install_linux(_identity: str) -> None:
    share = HOME / ".local/share"
    place("snapfang", HOME / ".local/bin/snapfang", 0o755)
    place(LINUX / "snapfang.desktop", share / "applications/snapfang.desktop")
    place("icon.svg", share / "icons/hicolor/scalable/apps/snapfang.svg")
    # Desktops trust an older index of the icons in this folder, and miss the new one, unless the folder is newer.
    (share / "icons/hicolor").touch()


def package_macos(identity: str) -> None:
    app = Path(".tmp/Snapfang.app")
    bundle(app, identity)
    run("ditto", "-c", "-k", "--keepParent", app, DIST / "snapfang-macos-arm64.zip")
    # The user drags the app into Applications inside the disk image.
    with tempfile.TemporaryDirectory() as temp:
        run("ditto", app, Path(temp, app.name))
        Path(temp, "Applications").symlink_to("/Applications")
        image = DIST / "snapfang-macos-arm64.dmg"
        run("hdiutil", "create", "-volname", "Snapfang", "-srcfolder", temp, "-format", "UDZO", "-ov", image)


def package_linux(_identity: str) -> None:
    version = re.search(r'^ *version: "(.*)"$', Path("package.blood").read_text(), re.MULTILINE)
    if not version:
        sys.exit("package.blood has no version.")
    # Lets package managers see that a preview build is newer when the version is the same.
    release = os.environ.get("GITHUB_RUN_NUMBER", "1")
    run("tar", "-czf", DIST / "snapfang-linux-x64.tar.gz", "snapfang")

    # Some systems let the group write to new folders, which would end up in the packages.
    os.umask(0o022)
    with tempfile.TemporaryDirectory() as temp:
        stage = Path(temp, "stage")
        place("snapfang", stage / "usr/bin/snapfang", 0o755)
        place(LINUX / "snapfang.desktop", stage / "usr/share/applications/snapfang.desktop")
        metadata = "me.dennise.snapfang.metainfo.xml"
        place(LINUX / metadata, stage / "usr/share/metainfo" / metadata)
        place("icon.svg", stage / "usr/share/icons/hicolor/scalable/apps/snapfang.svg")
        license = stage / "usr/share/licenses/snapfang/LICENSE"
        place("LICENSE", license)
        variables = os.environ | {"VERSION": version[1], "RELEASE": release, "STAGE": str(stage)}

        # Fedora and other systems with RPM.
        rpm = ["rpmbuild", "-bb", "--target", "x86_64", "--define", f"_topdir {temp}/rpm", LINUX / "snapfang.spec"]
        run(*rpm, env=variables)
        collect(Path(temp, "rpm/RPMS/x86_64"), "snapfang-*.rpm", "snapfang-linux-x64.rpm")

        # Arch Linux. Ubuntu has `makepkg` too, which refuses to run as root.
        shutil.copy(LINUX / "PKGBUILD", temp)
        arch = {"CARCH": "x86_64", "PKGEXT": ".pkg.tar.zst"}
        run("makepkg", "--nodeps", cwd=temp, env=variables | arch)
        collect(Path(temp), "snapfang-*.pkg.tar.zst", "snapfang-linux-x64.pkg.tar.zst")

        # Debian and Ubuntu, which keep the license somewhere else.
        place("LICENSE", stage / "usr/share/doc/snapfang/copyright")
        shutil.rmtree(stage / "usr/share/licenses")
        (stage / "DEBIAN").mkdir()
        (stage / "DEBIAN/control").write_text(DEBIAN_CONTROL.format(version=version[1], release=release))
        run("dpkg-deb", "--build", "--root-owner-group", stage, DIST / "snapfang-linux-x64.deb")


def bundle(app: Path, identity: str) -> None:
    """Puts the signed macOS app at the path `app`."""
    if identity != "-":
        create_certificate()
    place("packaging/macos/Info.plist", app / "Contents/Info.plist")
    place("packaging/macos/icon.icns", app / "Contents/Resources/icon.icns")
    place("snapfang", app / "Contents/MacOS/snapfang", 0o755)
    run("codesign", "--force", "--sign", identity, app)


def create_certificate() -> None:
    """Lets macOS recognize the app after an update. Its key stays in the login keychain."""
    command = ["security", "find-identity", "-p", "codesigning"]
    if '"Snapfang"' in subprocess.run(command, check=False, stdout=subprocess.PIPE, text=True).stdout:
        return
    with tempfile.TemporaryDirectory() as temp:
        config, key, certificate, identity = (Path(temp, name) for name in ("config", "key", "certificate", "identity"))
        config.write_text(CERTIFICATE_CONFIG)
        request = ["/usr/bin/openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "3650"]
        run(*request, "-config", config, "-keyout", key, "-out", certificate)
        # The keychain only reads files with a password. This one is gone in a moment.
        export = ["/usr/bin/openssl", "pkcs12", "-export", "-name", "Snapfang", "-passout", "pass:snapfang"]
        run(*export, "-inkey", key, "-in", certificate, "-out", identity)
        keychain = HOME / "Library/Keychains/login.keychain-db"
        options = ["-f", "pkcs12", "-k", keychain, "-P", "snapfang", "-x", "-T", "/usr/bin/codesign"]
        run("security", "import", identity, *options)


def place(source: str | Path, target: Path, mode: int = 0o644) -> None:
    target.parent.mkdir(parents=True, exist_ok=True)
    # A new file instead of new content keeps a running app working, and macOS from checking it against an old signature.
    target.unlink(missing_ok=True)
    shutil.copyfile(source, target)
    target.chmod(mode)


def collect(folder: Path, pattern: str, name: str) -> None:
    [file] = folder.glob(pattern)
    shutil.copyfile(file, DIST / name)


def run(*command: str | Path, **options) -> None:
    result = subprocess.run(command, check=False, **options)
    if result.returncode != 0:
        sys.exit(f"`{command[0]}` failed.")


RECIPES = {
    ("install", "darwin"): install_macos,
    ("install", "linux"): install_linux,
    ("package", "darwin"): package_macos,
    ("package", "linux"): package_linux,
}

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("recipe", choices=["install", "package"])
parser.add_argument("--identity", required=True, help='Signs the macOS app. "-" signs without a certificate.')
options = parser.parse_args()

recipe = RECIPES.get((options.recipe, sys.platform))
if not recipe:
    sys.exit("Snapfang only runs on macOS and Linux.")
if options.recipe == "package":
    DIST.mkdir(exist_ok=True)
recipe(options.identity)
