# 0016. Media Foundation on Windows

- Status: Accepted
- Date: 2026-12-30

## Context

Windows needed FFmpeg to record, play, and trim, and users had to install it themselves. FFmpeg also recorded only the displays of the first graphics card well. Windows itself comes with Media Foundation, which reads and writes H.264 in MP4 files.

## Decision

Do all three in [`native/video_win.c`](../../native/video_win.c), on one thread beside the window. `src/record.blood`, `src/video.blood`, and `src/playback.blood` start that job, ask whether it still runs, and stop it.

- **Pictures**: Desktop Duplication, on whichever graphics card has the display. Without one, on a turned display, and while Windows takes the display away, GDI copies the screen instead. Neither shows the controls, because Blood excludes them from captures. The pointer is drawn into each frame.
- **Encoding**: `IMFSinkWriter` gets NV12 in BT.709 at 60 frames per second. It tries the encoder of the graphics card, then the one of Windows, each first at a fixed quality and then at a fixed rate. HEVC comes last, for displays wider than the 4096 pixels of H.264.
- **Reading**: `IMFSourceReader` decodes to NV12, and our own code makes it smaller and turns it into RGBA. The converter of Media Foundation is slow and meant for single pictures.
- **Trimming**: Encodes again, for the reason in [0005](0005-trimming.md).

The alternatives were to ship FFmpeg with the app, which is larger than the app and has a license of its own, or to keep asking for it.

The N editions of Windows and Windows Server come without Media Foundation. The app loads it on first use, so everything but videos works there, and a recording says what to install.

## Consequences

- Windows users install nothing. Linux still uses FFmpeg, as decisions 0003, 0005, and 0014 describe.
- A crash loses the recording, because its index is written at the end. FFmpeg ran on its own and finished the file.
- Regions smaller than 48 pixels are recorded at 48, the least that the encoder takes.
- Displays wider than 4096 pixels need a graphics card that encodes HEVC, and the HEVC extension of Windows to play.
- `tests/windows.ps1` adds Media Foundation to GitHub's servers and hides FFmpeg from Snapfang. Those machines have no graphics card, so it does not cover the encoder of one.
