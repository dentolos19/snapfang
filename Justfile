set dotenv-load
set dotenv-filename := dotenv_file
set dotenv-override

environment := ""
dotenv_file := if environment == "" { ".env" } else { ".env." + environment }

# Signs the macOS app. "-" signs without a certificate, for a build machine.
identity := "Snapfang"

setup:
    blood toolchain install 0.0.26
    blood pkg fetch

[positional-arguments]
start *args:
    @blood run snapfang.main "$@"

build:
    blood build snapfang.main --release -o snapfang

# Puts the signed macOS app at the path `app`.
[macos]
[private]
bundle app: build certificate
    mkdir -p {{ app }}/Contents/MacOS {{ app }}/Contents/Resources
    cp macos/Info.plist {{ app }}/Contents/
    cp macos/icon.icns {{ app }}/Contents/Resources/
    install snapfang {{ app }}/Contents/MacOS/snapfang
    codesign --force --sign {{ identity }} {{ app }}

# Installs the app for the current user.
[macos]
install: (bundle "/Applications/Snapfang.app")
    mkdir -p ~/.local/bin
    ln -sf /Applications/Snapfang.app/Contents/MacOS/snapfang ~/.local/bin/snapfang

# Installs the app for the current user.
[linux]
install: build
    install -D -m 755 snapfang ~/.local/bin/snapfang
    install -D -m 644 packaging/linux/snapfang.desktop -t ~/.local/share/applications
    install -D -m 644 icon.svg ~/.local/share/icons/hicolor/scalable/apps/snapfang.svg
    # Desktops trust an older index of the icons in this folder, and miss the new one, unless the folder is newer.
    touch ~/.local/share/icons/hicolor

# Creates the certificate that lets macOS recognize the app after an update. Its key stays in the login keychain.
[macos]
[private]
certificate:
    #!/usr/bin/env bash
    set -euo pipefail
    if [ '{{ identity }}' = - ] || security find-identity -p codesigning | grep '"Snapfang"' > /dev/null; then exit; fi
    dir=$(mktemp -d)
    trap 'rm -rf "$dir"' EXIT
    printf '%s\n' '[req]' 'distinguished_name = name' 'x509_extensions = use' 'prompt = no' '[name]' 'CN = Snapfang' \
        '[use]' 'basicConstraints = critical,CA:FALSE' 'keyUsage = critical,digitalSignature' \
        'extendedKeyUsage = critical,codeSigning' > "$dir/config"
    /usr/bin/openssl req -x509 -newkey rsa:2048 -nodes -days 3650 -config "$dir/config" -keyout "$dir/key" -out "$dir/certificate"
    # The keychain only reads files with a password. This one is gone in a moment.
    /usr/bin/openssl pkcs12 -export -name Snapfang -inkey "$dir/key" -in "$dir/certificate" -passout pass:snapfang -out "$dir/identity"
    security import "$dir/identity" -f pkcs12 -k ~/Library/Keychains/login.keychain-db -P snapfang -x -T /usr/bin/codesign

# Builds the installers and the archive for this system into `dist/`. The `App Build` workflow releases them.
[macos]
package: (bundle ".tmp/Snapfang.app")
    mkdir -p dist
    ditto -c -k --keepParent .tmp/Snapfang.app dist/snapfang-macos-arm64.zip
    scripts/package_dmg.sh .tmp/Snapfang.app

[linux]
package: build
    mkdir -p dist
    tar -czf dist/snapfang-linux-x64.tar.gz snapfang
    scripts/package_deb.sh
    scripts/package_rpm.sh
    scripts/package_arch.sh

check:
    blood check && blood lint

test:
    blood test
