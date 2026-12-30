# 0014. Playing Recordings in the Window

- Status: Accepted, with Windows superseded by 0016
- Date: 2026-12-30

## Context

Play opened the video in the player of the system, which cannot show what a trim keeps. Blood cannot decode video, but it replaces a picture in its window fast enough for one.

## Decision

Show the video one frame at a time in place of the still picture, at the same size of up to 1600 pixels.

- **macOS**: `AVPlayer` in `native/tray_mac.m` decodes and keeps the time. A tool beside the app would need FFmpeg, which macOS does not have.
- **Windows and Linux**: FFmpeg, which trimming already needs, writes 30 raw frames per second to a pipe. `play_ffmpeg` shows each at its time, and a slow computer plays slower instead of skipping.

Pausing ends the player and keeps the time, and Play starts a new one there. Nothing waits in the background.

The menu of a recording still opens it in the player of the system. Without FFmpeg, that is what the button does too.

## Consequences

- The saved video keeps its own size and frame rate. Only what the window shows is smaller, and slower on Windows and Linux.
- Recordings have no sound, so there is none to keep in time.
