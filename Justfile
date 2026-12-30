set dotenv-load
set dotenv-filename := dotenv_file
set dotenv-override

environment := ""
dotenv_file := if environment == "" { ".env" } else { ".env." + environment }

setup: install

install:
    blood toolchain install 0.0.26
    blood pkg fetch

[positional-arguments]
start *args:
    @blood run snapfang.main "$@"

build:
    blood build snapfang.main --release -o snapfang

# Installs the macOS app and the `snapfang` command for the current user.
[macos]
install-app: build
    mkdir -p /Applications/Snapfang.app/Contents/MacOS /Applications/Snapfang.app/Contents/Resources ~/.local/bin
    cp macos/Info.plist /Applications/Snapfang.app/Contents/
    cp macos/icon.icns /Applications/Snapfang.app/Contents/Resources/
    install snapfang /Applications/Snapfang.app/Contents/MacOS/snapfang
    codesign --force --sign - /Applications/Snapfang.app
    ln -sf /Applications/Snapfang.app/Contents/MacOS/snapfang ~/.local/bin/snapfang

check:
    blood check && blood lint

test:
    blood test
