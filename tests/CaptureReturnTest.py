# SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
# SPDX-License-Identifier: LGPL-2.1-or-later

"""Capture overlay exits on a real window manager: keyboard focus, hidden editors, drawings.

The focus bug only exists between Qt, the X server and the window manager, so this drives the real
binary. It runs only on a dedicated private i3 display (focus_follows_mouse no, at least 1600x1000)
named by SPECTACULAR_TEST_DISPLAY, and is skipped otherwise. It needs xterm, xdotool, ImageMagick,
gdbus, dbus-run-session and kwriteconfig6, and starts its own session bus and settings.
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

SKIP = 77


def run(*args):
    return subprocess.check_output(args, text=True, timeout=10).strip()


def wait_for(predicate, description):
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.05)
    raise AssertionError(description)


def windows():
    result = subprocess.run(['xdotool', 'search', '--onlyvisible', '--pid', str(app.pid)], capture_output=True, text=True, check=False)
    return set(result.stdout.split())


def focus():
    return subprocess.run(['xdotool', 'getwindowfocus', '-f'], capture_output=True, text=True, check=False).stdout.strip()


def action(name):
    run('gdbus', 'call', '--session', '--dest', service, '--object-path', '/' + service.replace('.', '/'),
        '--method', 'org.freedesktop.Application.ActivateAction', name, '[]', '{}')


def drag(x, y, end_x, end_y):
    run('xdotool', 'mousemove', str(x), str(y), 'mousedown', '1', 'sleep', '0.1',
        'mousemove', str(end_x), str(end_y), 'sleep', '0.1', 'mouseup', '1')


def red_pixels(image):
    return float(run('magick', image, '-fuzz', '15%', '-fill', 'black', '+opaque', 'red', '-fill', 'white', '-opaque', 'red',
                     '-format', '%[fx:mean]', 'info:'))


def exercise(folder):
    global service
    wait_for(lambda: len(windows()) == 1, 'editor did not open')
    viewer, = windows()
    names = run('gdbus', 'call', '--session', '--dest', 'org.freedesktop.DBus', '--object-path',
                '/org/freedesktop/DBus', '--method', 'org.freedesktop.DBus.ListNames')
    service = 'org.kde.spectacular' if "'org.kde.spectacular'" in names else 'io.github.psychedelicshayna.spectacular'
    title = lambda: run('xdotool', 'getwindowname', viewer)
    wait_for(lambda: 'first.png' in title(), 'the first editor did not show its tab title')
    run(binary, '-E', folder / 'second.png')
    wait_for(lambda: 'second.png' in title() and focus() == viewer, 'second tab did not activate')

    # Escape and overlay Copy from a shortcut hand keyboard focus back to the visible editor, even
    # with the pointer over another application.
    for leave in ['Escape', 'ctrl+c']:
        before = title()
        action('RectangularRegionScreenShot')
        wait_for(lambda: focus() in windows() - {viewer}, 'region overlay did not take focus')
        if leave == 'ctrl+c':
            drag(900, 300, 1200, 500)
        run('xdotool', 'mousemove', '200', '250', 'key', leave)
        wait_for(lambda: windows() == {viewer} and focus() == viewer, leave + ' did not return keyboard focus')
        if title() != before:
            raise AssertionError(leave + ' changed the editor title to ' + title())
        run('xdotool', 'key', 'ctrl+Tab')
        wait_for(lambda: title() != before, 'Ctrl+Tab after ' + leave + ' did not reach the editor')

    # Enter on a shortcut overlay opens the capture in the editor that is already on screen.
    library = set(folder.glob('Screenshot_*'))
    action('RectangularRegionScreenShot')
    wait_for(lambda: focus() in windows() - {viewer}, 'region overlay did not take focus')
    drag(900, 300, 1200, 500)
    run('xdotool', 'mousemove', '200', '250', 'key', 'Return')
    wait_for(lambda: windows() == {viewer} and focus() == viewer and title().startswith('Screenshot_'),
             'Enter did not open the capture in the focused editor')
    if len(set(folder.glob('Screenshot_*')) - library) != 1:
        raise AssertionError('Enter did not write exactly one library file')

    # Requests arriving while the overlay holds a drawing leave it, and its destination, alone.
    original = folder / 'original.png'
    refused = folder / 'refused.png'
    run(binary, '-b', '-r', '-o', original)
    wait_for(lambda: viewer not in windows() and focus() in windows(), 'background region did not open')
    overlay = focus()
    drag(200, 200, 600, 500)
    run('xdotool', 'key', 'r')
    drag(270, 280, 480, 410)
    run(binary, '-r', '-o', refused)
    action('FullScreenScreenShot')
    run('xdotool', 'key', 'ctrl+s')
    wait_for(original.is_file, 'a conflicting request replaced the drawing or its destination')
    if red_pixels(original) < 0.1:
        raise AssertionError('the saved capture lost its rectangle')
    if refused.exists() or overlay in windows() or viewer in windows():
        raise AssertionError('overlay Save must not open the editor or write the refused destination')

    # Escape must not summon an editor that was hidden before the capture.
    run(binary, '-r')
    wait_for(lambda: focus() in windows(), 'second capture did not open')
    run('xdotool', 'key', 'Escape')
    wait_for(lambda: not windows(), 'Escape summoned a previously hidden editor')

    # Enter on a shortcut overlay brings back the hidden editor with the capture.
    library = set(folder.glob('Screenshot_*'))
    action('RectangularRegionScreenShot')
    wait_for(lambda: focus() in windows(), 'region overlay did not open')
    drag(900, 300, 1200, 500)
    run('xdotool', 'key', 'Return')
    wait_for(lambda: windows() == {viewer} and focus() == viewer and len(set(folder.glob('Screenshot_*')) - library) == 1,
             'Enter did not show the hidden editor with the capture')

    # A shortcut replacing an untouched overlay brings back the editor that was on screen.
    run(binary, '-E', folder / 'first.png')
    wait_for(lambda: viewer in windows() and focus() == viewer, 'hidden editor did not reactivate')
    run(binary, '-r', '-o', refused)
    wait_for(lambda: viewer not in windows() and focus() in windows(), 'clean overlay did not open')
    action('FullScreenScreenShot')
    wait_for(lambda: windows() == {viewer} and focus() == viewer, 'fullscreen shortcut did not return to the editor')
    if refused.exists():
        raise AssertionError('fullscreen shortcut inherited the superseded --output')


display = os.environ.get('SPECTACULAR_TEST_DISPLAY')
if not display:
    print('SPECTACULAR_TEST_DISPLAY is not set; skipping')
    sys.exit(SKIP)
if not os.environ.get('SPECTACULAR_TEST_BUS'):
    os.environ.update(DISPLAY=display, SPECTACULAR_TEST_BUS='1')
    os.execvp('dbus-run-session', ['dbus-run-session', '--', sys.executable, *sys.argv])
binary = Path(sys.argv[1]).resolve(strict=True)
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    os.environ.update(XDG_CONFIG_HOME=tmp + '/config', XDG_DATA_HOME=tmp + '/data', XDG_CACHE_HOME=tmp + '/cache')
    run('kwriteconfig6', '--file', 'spectacularrc', '--group', 'General', '--key', 'hideWindowDuringCapture', 'false')
    run('kwriteconfig6', '--file', 'spectacularrc', '--group', 'ImageSave', '--key', 'imageSaveLocation', root.as_uri() + '/')
    for name, color in [('first', 'lightblue'), ('second', 'coral')]:
        run('magick', '-size', '320x240', 'xc:' + color, root / (name + '.png'))
    with subprocess.Popen(['xterm', '-e', 'sleep', '120']) as other:
        try:
            wait_for(lambda: subprocess.call(['xdotool', 'search', '--onlyvisible', '--pid', str(other.pid)],
                                             stdout=subprocess.DEVNULL) == 0, 'fixture did not open')
            with subprocess.Popen([binary, '-E', root / 'first.png']) as app:
                try:
                    exercise(root)
                finally:
                    app.terminate()
        finally:
            other.terminate()
print('PASS')
