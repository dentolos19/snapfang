# 0010. Recording on Windows Without `ddagrab`

- Status: Superseded by 0016 and 0020
- Date: 2026-12-30

## Context

`ddagrab` needs a graphics card that decodes video, and only sees the displays of the first one. Virtual machines and remote sessions often have no such card, so recording failed there, and also on a display of a second card.

## Decision

Before a recording, the app asks Windows for the same device and video support as FFmpeg and looks for the display on the first card. When either is missing, it records with `gdigrab` instead, which FFmpeg also has.

`ddagrab` stays the first choice, because `gdigrab` copies the screen with the processor and can miss frames at 60 frames per second.

## Consequences

- Every display can be recorded, with fewer frames where only `gdigrab` works.
- GitHub's machines have no graphics card, so `tests/windows.ps1` covers `gdigrab` and not `ddagrab`.
