# 0024. Recording Through GNOME

- Status: Accepted
- Date: 2026-12-30

## Context

Recording on GNOME with Wayland needed `gpu-screen-recorder`, which Fedora does not package. `wf-recorder` cannot work there, because GNOME lacks the protocol it uses, but Snapfang still picked it.

## Decision

Ask GNOME for the screen through the `ScreenCast` portal, and record it with GStreamer, which GNOME already uses. `src/portal.blood` reads the answer, and `shared_command` in `src/record.blood` holds the recorder. An installed `gpu-screen-recorder` still goes first.

- **Connection**: The recorder gets the portal's own PipeWire connection, which has nothing but the shared screen. Through the usual one, a recorder without its screen silently takes the camera.
- **Permission**: GNOME asks which screen to share and offers to remember it. Snapfang keeps the token for that in its settings. It asks again when the chosen part is on another screen, and for every whole screen when there are several.
- **Encoder**: OpenH264 on the processor at quality 18. Fedora's drivers leave out H.264. A 2880 by 1800 screen with everything moving recorded at 58 frames per second with about four of 22 threads.
- **File**: Written in fragments that become a normal MP4 at the end. GNOME's own stop button takes the screen away before the recorder can finish, and the fragments still play.
- **Scale**: GNOME tells the place and scale of each display, because Blood rounds the scale and cannot list them.

## Consequences

- Stopping with GNOME's button can lose up to the last second or so.
- A recording shows one screen, not all of them.
- Other Wayland desktops still need one of the two tools.
