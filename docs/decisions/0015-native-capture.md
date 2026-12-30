# 0015. Native Screen Capture

- Status: Accepted
- Date: 2026-12-30

## Context

Decision 0001 captured screenshots by running `screencapture` on macOS and PowerShell on Windows, converting macOS captures to sRGB with `sips`, and decoding the resulting PNG file in Blood. On a Retina display that chain took over half a second per keybind press, plus up to 250 ms waiting for Snapfang's own window to leave the screen and ~80 ms for `osascript` on secondary macOS displays.

## Decision

Capture the display directly into memory inside `native` on macOS and Windows, behind `snapfang_capture_take`, `snapfang_capture_copy`, and `snapfang_main_display_height` in `native/tray.h`:

- **macOS**: Use `ScreenCaptureKit` (`SCScreenshotManager` on macOS 14+) in `native/tray_mac.m`, requesting sRGB `32BGRA` pixels directly and excluding Snapfang's own windows via `SCContentFilter` when hiding is enabled. Read the main display height directly from `NSScreen`.
- **Windows**: Use per-monitor DPI-aware GDI `BitBlt` and `GetDIBits` in `native/tray_win.c` instead of spawning PowerShell with `Add-Type`.
- **Linux and Fallback**: Keep `capture_into` in `src/capture.blood` as the path on Linux and as a fallback wherever `snapfang_capture_take` returns `0`.

## Consequences

- Still captures on macOS and Windows avoid subprocess startup, temporary PNG files, `sips`, and double encode/decode round-trips.
- macOS still captures no longer wait 250 ms for Snapfang's windows to hide when self-exclusion is active; recordings still wait because they run an external recorder.
- `package.blood` links `CoreGraphics` and `ScreenCaptureKit` on macOS.
