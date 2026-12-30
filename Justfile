set dotenv-load
set dotenv-filename := dotenv_file
set dotenv-override

environment := ""
dotenv_file := if environment == "" { ".env" } else { ".env." + environment }

# Signs the macOS app. "-" signs without a certificate, for a build machine.
identity := "Snapfang"

setup: install

[unix]
install:
    blood toolchain install 0.0.26
    blood pkg fetch

# Blood cannot install toolchains on Windows yet, so its installer has to provide 0.0.26.
[windows]
install:
    blood pkg fetch

[positional-arguments]
start *args:
    @blood run snapfang.main "$@"

build:
    blood build snapfang.main --release -o snapfang{{ if os() == "windows" { ".exe" } else { "" } }}

# Installs the macOS app and the `snapfang` command for the current user.
[macos]
install-app: build certificate
    mkdir -p /Applications/Snapfang.app/Contents/MacOS /Applications/Snapfang.app/Contents/Resources ~/.local/bin
    cp macos/Info.plist /Applications/Snapfang.app/Contents/
    cp macos/icon.icns /Applications/Snapfang.app/Contents/Resources/
    install snapfang /Applications/Snapfang.app/Contents/MacOS/snapfang
    codesign --force --sign {{ identity }} /Applications/Snapfang.app
    ln -sf /Applications/Snapfang.app/Contents/MacOS/snapfang ~/.local/bin/snapfang

# Creates the certificate that lets macOS recognize the app after an update. Its key stays in the login keychain.
[macos]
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

# Uses the built app with real keys and a real mouse, so it only runs on a build machine.
[windows]
test-app: build
    pwsh -File tests/windows.ps1
