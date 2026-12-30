# Agent Instructions

Snapfang is a desktop app for screenshots, annotation, and screen recording on macOS, Windows, and Linux. It is a [Blood](https://github.com/anomalyco/blood) package (`package.blood` and `.blood` files).

## Commands

- `just check`: Type check and lint. Blood has no formatter yet.
- `just test`: Run every test. They draw without a visible window and never capture the screen.
- `just install`: Build the app and install it for the current user.
- `tests/windows.ps1`: Uses the built app on Windows with real keys and a real mouse. It only runs on a build machine, and GitHub runs it with the other checks on every pull request and canary build. Its pictures and videos are in the `windows-app` artifact of the run.
- `blood guide`: Show the language's syntax and laws. `blood guide std` lists the standard library, and `blood guide list` lists every topic.

## Rules

- Read Blood's guides before you write Blood. The language is new, changes often, and is not what you remember.
- Keep the interface the same on every system. Put differences in `capture_command`, `record_command`, `open_overlay`, `open_controls`, and `native`. See [0002](docs/decisions/0002-one-interface.md).
- Use `native` only for what Blood cannot do, and decide what happens in `src/tray.blood`. See [0004](docs/decisions/0004-tray-and-controls.md).
- Never test with the user's own screen, clipboard, or Pictures folder. Set `HOME` to a temporary folder, and delete what you record. Quit a running Snapfang first, because a second one only hands its command over.
- Stop a process recorder by writing `q` to it, and finish Windows Media Foundation jobs through `TraySys.job_stop()` so the file is finalized. See [0003](docs/decisions/0003-recording.md) and [0016](docs/decisions/0016-windows-media-foundation.md).
- Draw redactions as solid black. Blurred or pixelated text can be recovered.

## Documentation

- [Product Specifications](PRODUCT.md)
- [Design System](DESIGN.md)
- [Documentation Guidelines](docs/README.md)
