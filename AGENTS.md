# Agent Instructions

Snapfang is a desktop app for screenshots, annotation, and screen recording on macOS and Linux. It is a [Blood](https://github.com/anomalyco/blood) package (`package.blood` and `.blood` files).

## Commands

- `just check`: Type check and lint. Blood has no formatter yet.
- `just test`: Run every test. They draw without a visible window and never capture the screen.
- `just install`: Build the app and install it for the current user.
- `just package`: Build the installers and the archive for the current system into `dist/`. The `App Build` workflow runs it on each system and releases the files.
- `blood guide`: Show the language's syntax and laws. `blood guide std` lists the standard library, and `blood guide list` lists every topic.

## Rules

- Read Blood's guides before you write Blood. The language is new, changes often, and is not what you remember.
- Keep the interface the same on every system. Put differences in `capture_command`, `record_command`, `open_overlay`, `open_controls`, and `native`. See [0002](docs/decisions/0002-one-interface.md).
- Use `native` only for what Blood cannot do, and decide what happens in `tray.blood`, `portal.blood`, and `frame.blood` in `src/platform/`. See [0004](docs/decisions/0004-tray-and-controls.md), [0021](docs/decisions/0021-asking-the-desktop-on-wayland.md), and [0022](docs/decisions/0022-title-bar-on-gnome.md).
- Never test with the user's own screen, clipboard, or Pictures folder. Set `HOME` to a temporary folder, and delete what you record. Quit a running Snapfang first, because a second one only hands its command over.
- Stop a recorder by writing `q` to it, so that it finishes the file. See [0003](docs/decisions/0003-recording.md).
- Draw redactions as solid black. Blurred or pixelated text can be recovered.

## Documentation

- [Product Specifications](PRODUCT.md)
- [Design System](DESIGN.md)
- [Documentation Guidelines](docs/README.md)
- [Usage Guide](docs/guides/usage.md)
- [Local Development](docs/guides/development.md)
- [Releases](docs/guides/releases.md)
