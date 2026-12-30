# 0007. Deleting to the Trash

- Status: Accepted
- Date: 2026-12-30

## Context

A screenshot can be deleted in the app, and it may have been saved. A recording always has a file. Blood can remove files, but not move them to the Trash.

## Decision

Delete the shot and its files together and without a question, but only move files to the Trash. That takes one more native function on macOS and Windows, and `gio trash` on Linux. A file that cannot be moved stays, and so does its shot.

Undo brings back the last deleted screenshot, which is still in memory. It does not bring back a recording, because that is only its file.

## Consequences

- Undo does not take files out of the Trash. A screenshot that comes back has to be saved again.
- Only what is in the filmstrip can be deleted. Older files are left to the file manager.
