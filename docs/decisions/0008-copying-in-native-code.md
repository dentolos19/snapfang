# 0008. Copying in Native Code

- Status: Accepted
- Date: 2026-12-30

## Context

Blood 0.0.26 and 0.0.27 refuse to build their own `ui.desktop` package on Windows ([anomalyco/blood#214](https://github.com/anomalyco/blood/issues/214)), so neither the app nor its tests built there. Snapfang only used it to copy a PNG to the clipboard.

## Decision

Copy the PNG with `snapfang_copy_png` in `native`, and drop `ui.desktop`. Vendoring a repaired package was the alternative, but it holds dialogs, notifications, and a credential store that the app never uses.

## Consequences

- One more function that Blood does not check, on macOS and Windows. Linux still uses `wl-copy` or `xclip`.
