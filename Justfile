environment := ""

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

# Installs the app for the current user.
install: build
    uv run --script scripts/publishing.py install --identity={{ quote(identity) }}

# Builds the installers and the archive for this system into `dist/`. The `App Build` workflow releases them.
package: build
    uv run --script scripts/publishing.py package --identity={{ quote(identity) }}

check:
    blood check && blood lint

test:
    blood test
