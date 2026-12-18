# <img src="logo.png" width="48"/> Spectacle - The KDE Screenshot Utility

Spectacle is a screenshot taking utility for the KDE desktop. Spectacle
can also be used in non-KDE X11 desktop environments.

![Screenshot of Spectacle](https://cdn.kde.org/screenshots/spectacle/spectacle.png)

## Annotating

The capture overlay and the editor share one set of tools, numbered like
Excalidraw. Press a number to pick the first tool in that slot and press it again
to step through the rest of the slot. Press and hold a grouped button to choose
from its menu; in the editor, right-clicking it opens the menu too.

| Key | Tools | Letter keys |
| --- | --- | --- |
| 1 | Select, Crop (Crop first in the capture overlay) | V or S, C |
| 2 | Rectangle | R |
| 3 | Diamond | D |
| 4 | Ellipse | O |
| 5 | Arrow | A |
| 6 | Line | L |
| 7 | Pencil, Highlighter | P, H |
| 8 | Text, Vertical text, Number stamp | T, N |
| 9 | Image: click to place the clipboard image | I |
| 0 | Eraser, Blur, Pixelate | E, B, X |

Tool keys do nothing while you type text. The editor starts with Select. A
selected object's properties can be edited under any tool, from the properties
panel and the colour wheel alike. In the editor, middle-drag pans, Ctrl+wheel
zooms by 10 % per notch, and right-click with a colour tool opens the colour
wheel. Ctrl+T transforms the selection; Enter applies the change and Esc cancels
it. The selected object's style cannot be edited while a transform is open.

Pasting or inserting an image larger than the canvas, or in the capture overlay
larger than the capture, asks what to do. In the editor, Yes grows the canvas to
fit the image and No scales the image down to the canvas. In the capture overlay,
Yes accepts the capture and opens the image full size in the editor, and No
scales the image to fit the capture. Esc removes the image in both.

## Working in a narrow window

Use the overflow menu for actions that no longer fit on the toolbar. Drag the
grips beside history and between the editor panels to resize them. Scroll long
messages to read the details without losing the canvas.

## Where captures go

Every capture you accept, or save from the capture overlay, is written straight
into your screenshot folder (the Save Location setting) using the filename
template, and the history grid lists those files newest first. There is no
hidden copy. Deleting a file removes its entry, but temporarily unavailable
folders keep their entries. Copying from the overlay puts the image on the
clipboard and writes nothing. Turn off **Save file to default folder** to keep
new captures as unsaved tabs until you save them.

Automatic captures from separate instances never replace one another. An explicit
`-o` path applies only to that capture. If automatic saving is off, **Save** in
that tab still uses the requested path.

Use **Save As** to make a separate copy of a history preview. After saving a
tab under a new name, opening its original file shows the original again.

`<#>` in the template continues from the highest number already in the folder,
whatever date the earlier files carry, so a template such as
`<#>_flamesnip_<yyyy>-<MM>-<dd>_<HH>-<mm>-<ss>` picks up an existing flamesnip
numbering. History from older builds, which kept its own copies under
`~/.local/share/spectacular/history/files`, is moved into the screenshot folder
the first time this version starts.

## Tabs and closing

Each capture or opened image is a tab. Closing a tab with unsaved changes asks
whether to **Save**, **Discard** or **Cancel**; closing the window or quitting
with unsaved tabs asks once, with **Save All**, **Discard All** and **Cancel**.
A save that is cancelled or fails keeps every tab open. Running
`spectacular -r` while the window is open takes a new capture without closing
any tab, and the first time the window opens it appears on the screen where the
capture was taken.

Leaving the capture overlay with Esc, Copy or Save gives the keyboard back to
the editor if you were in it and it is still on screen. An editor that was
hidden or minimized stays that way. While the editor is open, a screenshot
shortcut works like its own New Screenshot, so Enter opens the capture there.
While the overlay holds a drawing, a capture request from outside it (another
`spectacular` command, a shortcut, a D-Bus call, or the editor's New Screenshot)
is refused and the overlay is brought back to the front; an untouched overlay or
a countdown is replaced.

Returning to the viewer keeps the active tab on screen until you choose a
history thumbnail. Copy, Save As and Extract Text use the preview you see.

If you close a tab during a transform, **Cancel** leaves the handles active.
Press Escape to undo the preview, or choose **Save** to keep it.

## Cancelling a capture

On X11, middle-click or right-click to cancel a capture waiting for a click.
Escape also cancels unless another application has reserved it. Other keys
still go to the focused application.

For a region capture, the controls follow the pointer between monitors. When
you adjust a selection with the keyboard, the magnifier follows the edge you
are changing.

## Building and installing

Spectacular needs this repository's fork of Kollage, not KDE's KQuickImageEditor.

With Nix flakes on x86_64 Linux, `nix run github:PsychedelicShayna/spectacular`
starts it, and `nix build` produces `result/bin/spectacular`. The flake builds
Kollage from the revision recorded in `flake.lock`; to try a local Kollage
checkout instead, add `--override-input kollage path:/absolute/path/to/kollage`.

On Arch Linux, check out Kollage next to this repository as `../kollage` and
install the dependencies listed in both `PKGBUILD` files. `make package` builds,
tests and packages Spectacular into `dist/` without installing anything;
`sudo make install-all` packages and installs Kollage, then Spectacular. Both run
makepkg on a copy of `PKGBUILD` in `build/makepkg/`, so packaging never changes
tracked files.

`make test` includes a startup test that opens an image in the built
`spectacular` with the offscreen Qt platform and its own D-Bus session. It fails
if the editor does not show the image, if the application prints any QML warning
or error, or if it does not exit cleanly. It needs `dbus-run-session`.

## Get help
You can get help in :
* Forum: https://discuss.kde.org/tag/spectacle
* Matrix: https://matrix.to/#/#kde:kde.org
* IRC: irc://irc.libera.chat/kde
## Contributing

Spectacle is developed under the KDE umbrella and uses KDE infrastructure
for development.

Please see the file [`CONTRIBUTING`](./CONTRIBUTING.md) for details on coding style and how
to contribute patches. Please note that pull requests on GitHub aren't
supported. The recommended way of contributing patches is via KDE's
instance of GitLab at https://invent.kde.org/plasma/spectacle.

When building Spectacle yourself (including when using kde-builder), you may
find that Spectacle is not authorized to take screenshots or recordings with
your system's installed KWin. To work around this, you can either also build
KWin from source, or use the `KWIN_SCREENSHOT_NO_PERMISSION_CHECKS=1`/\
`KWIN_WAYLAND_NO_PERMISSION_CHECKS=1` environment variables in your session.

## Release Schedule

Spectacle is released by KDE's release service and has three
major releases every year. They are numbered YY.MM, where YY is the two-
digit year and MM is the two-digit month. Major releases are made in April,
August and December every year. The Spectacle version follows the KDE
release service version.

## Reporting Bugs

Please report bugs at KDE's Bugzilla, available at https://bugs.kde.org/.

For discussions, the `#kde-devel` IRC channel and the kde-devel mailing list
are good places to post.
