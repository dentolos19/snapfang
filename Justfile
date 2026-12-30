set dotenv-load
set dotenv-filename := dotenv_file
set dotenv-override

environment := ""
dotenv_file := if environment == "" { ".env" } else { ".env." + environment }

# Signs the macOS app. "-" signs without a certificate, for a build machine.
identity := "Snapfang"

[unix]
setup:
    blood toolchain install 0.0.26
    blood pkg fetch

# Blood cannot install toolchains on Windows yet, so its installer has to provide 0.0.26.
[windows]
setup:
    blood pkg fetch

[positional-arguments]
start *args:
    @blood run snapfang.main "$@"

build:
    blood build snapfang.main --release -o snapfang{{ if os() == "windows" { ".exe" } else { "" } }}

# Installs the app for the current user.
[macos]
install: build certificate
    mkdir -p /Applications/Snapfang.app/Contents/MacOS /Applications/Snapfang.app/Contents/Resources ~/.local/bin
    cp macos/Info.plist /Applications/Snapfang.app/Contents/
    cp macos/icon.icns /Applications/Snapfang.app/Contents/Resources/
    install snapfang /Applications/Snapfang.app/Contents/MacOS/snapfang
    codesign --force --sign {{ identity }} /Applications/Snapfang.app
    ln -sf /Applications/Snapfang.app/Contents/MacOS/snapfang ~/.local/bin/snapfang

# Installs the app for the current user.
[linux]
install: build
    install -D -m 755 snapfang ~/.local/bin/snapfang
    install -D -m 644 packaging/linux/snapfang.desktop -t ~/.local/share/applications
    install -D -m 644 icon.svg ~/.local/share/icons/hicolor/scalable/apps/snapfang.svg

# Installs the app for the current user.
[windows]
install: build
    # The same places as the installer in packaging/windows, so either one updates the other.
    mkdir -p "$LOCALAPPDATA/Programs/Snapfang"
    cp snapfang.exe "$LOCALAPPDATA/Programs/Snapfang/"
    powershell -NoProfile -Command '$ErrorActionPreference = "Stop"; $link = (New-Object -ComObject WScript.Shell).CreateShortcut("$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Snapfang.lnk"); $link.TargetPath = "$env:LOCALAPPDATA\Programs\Snapfang\snapfang.exe"; $link.Save()'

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

check:
    blood check && blood lint

test:
    blood test
