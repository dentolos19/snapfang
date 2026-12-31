# 0028. Saving Automatically and Where

- Status: Accepted
- Date: 2026-12-31

## Context

Screenshots were only saved on request, so quitting lost the others. Everything went to `Pictures/Snapfang`, which 0002 had fixed.

## Decision

Offer a switch, off by default, that saves every screenshot as it is copied, and one folder for screenshots, recordings, and trims.

- **Recordings**: They have no switch. A recorder writes to a file from the start, so without one there would be nothing to show.
- **Choosing**: The panel of macOS, and the file chooser of the desktop portal on Linux, both behind `snapfang_ask_folder`. `ui.desktop` of Blood has a dialog on macOS but none on Linux, and 0008 dropped it.
- **Saved Value**: An empty folder in the settings means `Pictures/Snapfang`, so the settings do not hold the name of the user's home.
- **Same Second**: A second file gets a number after its name instead of replacing the first.

## Consequences

- What is saved automatically is the screenshot as it was taken. Save after a change adds a second file, so a redacted screenshot still has its original in the folder until it is deleted.
- When the folder cannot be written to, the window opens and says so. The screenshot stays in the filmstrip, but a recording does not start.
- Earlier files stay where they are when the folder changes.
- Linux without a desktop portal can only change `folder` in `settings.json`.
