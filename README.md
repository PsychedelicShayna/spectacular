# <img src="logo.png" width="48"/> Spectacle - The KDE Screenshot Utility

Spectacle is a screenshot taking utility for the KDE desktop. Spectacle
can also be used in non-KDE X11 desktop environments.

![Screenshot of Spectacle](https://cdn.kde.org/screenshots/spectacle/spectacle.png)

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

Returning to the viewer keeps the active tab on screen until you choose a
history thumbnail. Copy, Save As and Extract Text use the preview you see.

If you close a tab during a transform, **Cancel** leaves the handles active.
Press Escape to undo the preview, or choose **Save** to keep it.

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
