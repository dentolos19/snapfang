# 0005. Trimming With System Tools

- Status: Accepted, with the system's own player superseded by 0014 and Windows by 0016
- Date: 2026-12-30

## Context

Recordings should open in the window like screenshots do, and lose their start and end there. Blood can neither read nor write video.

## Decision

Run a tool beside the app, as for recording: `osascript` with AVFoundation and `avconvert` on macOS, and FFmpeg on Windows and Linux. The window shows single frames, and Play opens the video in the system's own player.

Encode the part that is kept again instead of copying it. A copy is instant and exact, but it has to begin at a full frame, so what was cut before the start would stay inside the file. That is the same reason redactions are solid black.

On macOS use H.264, which plays in more places, up to 4,194,304 pixels. Above that `avconvert` halves 60 frames per second with it, so use HEVC.

Save the result as a new video, and only move it into the folder once it is whole.

## Consequences

- Trimming takes a moment, and loses a little quality that is not visible.
- Trimmed recordings of a whole large display are HEVC, which some browsers and older Windows need an extension for.
- Linux without FFmpeg can record with the other tools, but not trim. The window says so.
