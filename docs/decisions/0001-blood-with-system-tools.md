# 0001. Blood With System Capture Tools

- Status: Accepted, with macOS and Windows screenshots superseded by 0015, and those of GNOME on Wayland by 0021
- Date: 2026-12-29

## Context

The app must be written in Blood and run on macOS, Windows, and Linux. Blood 0.0.26 draws windows on all three, but it has no screen capture.

## Decision

Run a capture tool that belongs to the system: `screencapture` on macOS, PowerShell with .NET on Windows, and the first installed of `spectacle`, `gnome-screenshot`, `grim`, and `maim` on Linux. Calling each system's capture API through C was the alternative. It needs a separate C or Objective-C layer for four window systems, for the same pixels.

## Consequences

- Linux users may have to install a tool. The app names the ones it can use.
- A capture takes a few hundred milliseconds, because a process has to start.
- Blood is pre-alpha, so `package.blood` pins the version. Expect changes to the code with every upgrade.
