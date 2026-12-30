# 0020. Without Windows

- Status: Accepted
- Date: 2026-12-30

## Context

Windows had the most code of its own: a tray, a keyboard hook, a recorder and player on Media Foundation, an installer, and a test with real keys and a real mouse. Snapfang is made on macOS and Linux, and the Windows app got little use.

## Decision

Support only macOS and Linux. The code, installer, tests, and builds for Windows are gone. The commit before the one that added this file still has all of them.

Earlier decisions stay as they were written. What they say about Windows no longer applies.

## Consequences

- `TraySys` no longer records, trims, or reads videos. A tool beside the app does that on both systems.
- The next canary release has no files for Windows. An installed Snapfang there keeps working, but gets no updates.
- Bringing Windows back means starting from that commit, and Blood still supports it.
