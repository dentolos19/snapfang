# 0003. Recording Through a Second Process

- Status: Accepted, with the `.recording` file superseded by 0004, Windows by 0016, and GNOME by 0024
- Date: 2026-12-29

## Context

Blood cannot encode video. A recording must keep the display's resolution, stay in sync with a Stop button, and survive the app being closed or crashing.

## Decision

Run a recorder beside the app: `screencapture` on macOS, FFmpeg with `ddagrab` on Windows, and `gpu-screen-recorder`, `wf-recorder`, or FFmpeg on Linux. FFmpeg and `wf-recorder` use H.264 at quality 18, where it stops looking different from the screen.

The app writes a line to the recorder every second and `q` to stop it. On macOS and Linux a small shell loop turns `q`, or the app going away, into the interrupt signal that makes the recorder finish its file.

The file `.recording` marks a running recording. A second `snapfang record` deletes it to stop the first. It holds a time, so one left by a crash is ignored after five seconds.

## Consequences

- Windows users must install FFmpeg.
- macOS writes `.mov` files, and the other systems write `.mp4` files.
- macOS only stores a frame when the screen changes, so a still screen gives a low average frame rate.
