# Design System

A camera viewfinder in a dark room. The screenshot is the only bright thing in the window, and the controls stay quiet around it. It looks the same on every system.

## Layout

- **Bar**: The five captures on the left, the size of the screenshot or the last message in the middle, and Delete, Undo, Copy, Save, and Settings on the right. In narrow windows the captures show only their icons.
- **Stage**: The screenshot on a dotted background, scaled down to fit and never up.
- **Settings**: Take the place of the screenshot, in the same frame as the launcher and in the order of a capture. The left column has what starts one: the keys, and the switch that takes over those of the system. The right column has what follows: while a region is selected, after a capture with the folder for files, and at sign-in. All of it fits into the smallest window without scrolling. The bar then holds only the title, the last message, and Done in place of the Settings button. Done or Escape closes them, and so does opening a screenshot. A long folder shows only its end.
- **Launcher**: Fills the stage when there is no screenshot, with one cell for each action, what it does, and its key. Three are in the first row and two wider ones in the second.
- **Filmstrip**: The last eight screenshots and recordings on the left, newest first. Recordings have a play sign. It appears with the second one, and a click opens one again.
- **Dock**: Annotation tools and colors, floating below the screenshot. The first letter of a tool picks it, and in narrow windows the tools show only their icons. For a recording it holds Play or Pause, the two handles of the trim with a white dot where the video is, and Trim.

macOS draws its window buttons over the bar, so the bar is 52 points high and its content starts to the right of them there. On Linux the window keeps its own title bar above the bar, unless the desktop draws none, as GNOME does on Wayland. There the bar takes its place, with Minimize, Maximize, and Close at the right end. A drag moves the window, a double click maximizes it, a right click opens the menu of the desktop, and the edges of the window resize it.

## Logo

The corners of a viewfinder, with the top two drawn as fangs. The fangs are white, the bottom corners are orange, and the background is the color of the bars.

- [`icon.svg`](icon.svg) is the source. Everything below is made from it, so change them together.
- [`packaging/macos/icon.icns`](packaging/macos/icon.icns) holds the logo at 824 of 1024 pixels, the size macOS expects. [`banner.png`](docs/banner.png) uses it as it is.
- `logo_covers` in [`native/tray.h`](native/tray.h) repeats its shape for the tray.

## Region Picker

A frozen picture of the display covers the whole display. Dragging lights up the selection between corner brackets and darkens the rest. The brackets are orange for a screenshot or a page and red for a recording. Escape cancels. A click without a drag does nothing.

## Tray

- The icon is the logo in one color, and a red dot while recording. It takes the color of the menu bar on macOS, and is orange on Linux. macOS also shows the elapsed time beside it, and Linux shows it on hover.
- The menu lists the five actions, Show Snapfang, and Quit Snapfang. While recording it holds only Stop Recording and Quit Snapfang, and while a page is scrolled only Finish Scroll, Cancel Scroll, and Quit Snapfang.

## Recording Controls

A small capsule with a red dot, the elapsed time, and Stop. It sits at the bottom middle of the display, or at the top middle when the bottom would be recorded and the system cannot hide it. It never takes the keyboard from the app in front.

## Scroll Controls

The same capsule, wider, with the height of the page so far, Auto, Cancel, and Done. Auto is only there where Snapfang can scroll by itself, and is lit while it does. The capsule stays beside the area: at the bottom or top, in the middle, on the right, or on the left. When the area leaves no room, it sits over the bottom middle where the system can hide it, and otherwise the tray and the key end the page. When a frame does not continue the page, it says to scroll back a little.

## Notification

A small card in the bottom right corner with the capture, what happened to it, and what a click does. It also says when a page stopped early. It shows for five seconds after a capture and never takes the keyboard from the app in front. The next capture closes it first.

## Behavior

- The window hides before a capture and stays in the tray afterwards. A click on the notification opens it. The settings can turn the notification off, or keep the window on screen while a region is selected, but never while a page is, which has to be free. The window returns by itself when something went wrong.
- When the system starts Snapfang, only the tray icon shows. Without a tray, the window opens.
- A right click opens a menu on a screenshot, a recording, a mark, and each capture. It selects what was clicked and offers only what works there.
- New keys are pressed, not typed. They need Ctrl, Alt, or Cmd, or a function key, and two actions cannot share them. Keys taken over from the system show a lock and cannot be changed.
- While recording, Record becomes a red Stop button with the elapsed time, and the other buttons are off.
- A page starts with what was selected, and ends with Done, the key, the end of the page when Auto is on, or the largest height. Escape cancels it from any app, and only during that time.
- Select takes the mark under the pointer, puts corner brackets around it, and moves it with a drag. A color recolors it, and Delete removes it.
- The picture of a recording follows the handle that moved last. The arrow keys move that handle by a tenth of a second.
- A recording plays where its picture is, from one handle to the other. Whatever the user does pauses it, and Play goes on from there. Moving a handle starts over.
- A trim is a new video beside the original, as a crop is a new screenshot.
- Undo takes back the last change to the marks. On a screenshot without changes it opens the one before it, and it never deletes a screenshot. It also brings back the screenshot that was deleted last.
- Deleting does not ask first. Files go to the Trash, and the menu says so.
- The window also hides while recording, unless nothing else can stop it.
- Closing the window leaves the app in the tray. Without a tray it quits.

## Colors

The interface colors are in [`style.blood`](src/style.blood), and the icons are in [`icons.blood`](src/icons.blood).

- **Orange**: What is selected or switched on, Save, and Trim. It carries dark text, because white is too faint on it.
- **Red**: Recording only.
- **Grays**: Everything else.

Annotation colors are in `COLORS` in [`editor.blood`](src/editor.blood). Each one has a name for screen readers.

## Writing

Buttons are one word, or two when one would be unclear. Messages are full sentences that say what to do next.
