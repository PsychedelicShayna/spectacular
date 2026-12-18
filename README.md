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
