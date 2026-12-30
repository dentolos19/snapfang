# Design System

One dark window that looks the same on every system, built from Blood's own `ui.kit` components.

## Layout

- **Top Row**: The four captures on the left. Undo, Copy, and Save on the right.
- **Second Row**: Annotation tools and colors, only when there is a screenshot.
- **Middle**: The screenshot, scaled down to fit and never up. When there is none, the four actions and their keys.
- **Bottom**: One line that says what just happened.

macOS draws its window buttons over the content, so the top row starts 28 points lower there.

## Region Picker

A frozen picture of the display covers the whole display. Dragging lights up the selection and darkens the rest. Escape cancels. A click without a drag does nothing.

## Tray

- The icon is the corners of a frame, and a red dot while recording. macOS also shows the elapsed time beside it, and the other systems show it on hover.
- The menu lists the four actions, Show Snapfang, and Quit Snapfang. While recording it holds only Stop Recording and Quit Snapfang.

## Recording Controls

A small window with a red dot, the elapsed time, and Stop. It sits at the bottom middle of the display, or at the top middle when the bottom would be recorded and the system cannot hide it. It never takes the keyboard from the app in front.

## Behavior

- The window hides before a capture and returns with the result.
- While recording, Record becomes a red Stop button with the elapsed time, and the other buttons are off.
- The window also hides while recording, unless nothing else can stop it.
- Closing the window leaves the app in the tray. Without a tray it quits.

## Colors

`ui.Theme.dark()` provides every interface color. Annotation colors are in `COLORS` in [`editor.blood`](src/editor.blood). Each one has a name for screen readers.

## Writing

Buttons are one word, or two when one would be unclear. Messages are full sentences that say what to do next.
