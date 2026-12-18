# SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
# SPDX-License-Identifier: LGPL-2.1-or-later

"""Capture overlay exits on a real window manager: keyboard focus, hidden editors, drawings.

The focus bug only exists between Qt, the X server and the window manager, so this drives the real
binary. It runs only on a private Xvfb display running i3 (focus_follows_mouse no, at least
1600x1000) named by SPECTACULAR_TEST_DISPLAY, and is skipped otherwise. It always uses Qt's X11
backend, never Wayland, and refuses a display that no private Xvfb serves. It needs xterm, xdotool,
ImageMagick, gdbus, dbus-send, dbus-monitor, dbus-run-session and kwriteconfig6, and starts its own
session bus and settings.
"""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

SKIP = 77
SERVICE = 'io.github.psychedelicshayna.spectacular'


def private_server(display):
    # The X server holding the display's lock file must be an Xvfb serving it, which shows nothing
    # on any real desktop.
    number = display.removeprefix(':').split('.')[0]
    try:
        pid = int(Path('/tmp/.X' + number + '-lock').read_text().strip())
        command = Path('/proc/' + str(pid) + '/cmdline').read_bytes().split(b'\0')
    except (OSError, ValueError):
        return False
    return Path(os.fsdecode(command[0])).name == 'Xvfb' and os.fsencode(':' + number) in command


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
    names = run('gdbus', 'call', '--session', '--dest', 'org.freedesktop.DBus', '--object-path',
                '/org/freedesktop/DBus', '--method', 'org.freedesktop.DBus.ListNames')
    application = 'org.kde.spectacular' if "'org.kde.spectacular'" in names else SERVICE
    run('gdbus', 'call', '--session', '--dest', application, '--object-path', '/' + application.replace('.', '/'),
        '--method', 'org.freedesktop.Application.ActivateAction', name, '[]', '{}')


def drag(x, y, end_x, end_y):
    run('xdotool', 'mousemove', str(x), str(y), 'mousedown', '1', 'sleep', '0.1',
        'mousemove', str(end_x), str(end_y), 'sleep', '0.1', 'mouseup', '1')


def red_pixels(image):
    return float(run('magick', image, '-fuzz', '15%', '-fill', 'black', '+opaque', 'red', '-fill', 'white', '-opaque', 'red',
                     '-format', '%[fx:mean]', 'info:'))

def open_overlay(name):
    previous = focus()
    action(name)
    wait_for(lambda: focus() != previous and focus() in windows() - {viewer}, 'the capture overlay did not take focus')


def exercise(folder, terminal):
    global viewer
    wait_for(lambda: len(windows()) == 1, 'editor did not open')
    viewer, = windows()
    title = lambda: run('xdotool', 'getwindowname', viewer)
    library = lambda: set(folder.glob('shot_*'))
    wait_for(lambda: 'first.png' in title(), 'the first editor did not show its tab title')
    run(binary, '-E', folder / 'second.png')
    wait_for(lambda: 'second.png' in title() and focus() == viewer, 'second tab did not activate')

    # Escape and overlay Copy from a shortcut hand keyboard focus back to the visible editor, even
    # with the pointer over another application; so does Escape after a second shortcut replaced
    # the first overlay.
    for leave, overlays in [('Escape', 1), ('ctrl+c', 1), ('Escape', 2)]:
        before = title()
        for _ in range(overlays):
            open_overlay('RectangularRegionScreenShot')
        if leave == 'ctrl+c':
            drag(900, 300, 1200, 500)
        run('xdotool', 'mousemove', '200', '250', 'key', leave)
        wait_for(lambda: windows() == {viewer} and focus() == viewer, leave + ' did not return keyboard focus')
        if title() != before:
            raise AssertionError(leave + ' changed the editor title to ' + title())
        run('xdotool', 'key', 'ctrl+Tab')
        wait_for(lambda: title() != before, 'Ctrl+Tab after ' + leave + ' did not reach the editor')

    # Escape does not activate a visible editor that did not have the keyboard.
    run('xdotool', 'windowactivate', '--sync', terminal)
    open_overlay('RectangularRegionScreenShot')
    run('xdotool', 'key', 'Escape')
    wait_for(lambda: windows() == {viewer}, 'Escape did not close the overlay')
    time.sleep(0.5)
    if focus() == viewer:
        raise AssertionError('Escape activated an editor that did not have the keyboard')
    run('xdotool', 'windowactivate', '--sync', viewer)

    # The editor's Ctrl+N does not replace a drawing. A request refused after another application
    # took the keyboard from the overlay does not make Escape focus the editor afterwards.
    wait_for(lambda: focus() == viewer, 'the editor did not get the keyboard back')
    open_overlay('RectangularRegionScreenShot')
    overlay = focus()
    drag(200, 200, 600, 500)
    run('xdotool', 'key', 'r')
    drag(270, 280, 480, 410)
    run('xdotool', 'windowfocus', '--sync', viewer, 'key', 'ctrl+n')
    wait_for(lambda: overlay in windows() and focus() == overlay, "the editor's Ctrl+N replaced the drawing")
    run('xdotool', 'windowactivate', '--sync', terminal)
    wait_for(lambda: focus() == terminal, 'the terminal did not take the keyboard from the overlay')
    action('FullScreenScreenShot')
    wait_for(lambda: overlay in windows() and focus() == overlay, 'a refused shortcut did not bring the overlay back')
    run('xdotool', 'key', 'Escape')
    wait_for(lambda: windows() == {viewer}, 'Escape did not close the overlay')
    time.sleep(0.5)
    if focus() == viewer:
        raise AssertionError('Escape focused the editor after another application had taken the keyboard')
    run('xdotool', 'windowactivate', '--sync', viewer)

    # Enter on a shortcut overlay opens the capture in the editor that is already on screen.
    before = library()
    open_overlay('RectangularRegionScreenShot')
    drag(900, 300, 1200, 500)
    run('xdotool', 'mousemove', '200', '250', 'key', 'Return')
    wait_for(lambda: windows() == {viewer} and focus() == viewer and title().startswith('shot_'),
             'Enter did not open the capture in the focused editor')
    if len(library() - before) != 1:
        raise AssertionError('Enter did not write exactly one library file')

    # Requests arriving while the overlay holds a drawing, still being drawn or finished, leave it
    # and its destination alone.
    original = folder / 'original.png'
    refused = folder / 'refused.png'
    run(binary, '-b', '-r', '-o', original)
    wait_for(lambda: viewer not in windows() and focus() in windows(), 'background region did not open')
    overlay = focus()
    drag(200, 200, 600, 500)
    run('xdotool', 'key', 'r', 'mousemove', '270', '280', 'mousedown', '1', 'sleep', '0.1', 'mousemove', '480', '410')
    run(binary, '-r', '-o', refused)
    action('FullScreenScreenShot')
    run('xdotool', 'mouseup', '1')
    run(binary, '-r', '-o', refused)
    # Direct D-Bus callers wait for a result signal, so a refused request reports a failure.
    with subprocess.Popen(['dbus-monitor', '--session', "type='signal',interface='" + SERVICE + "'"],
                          stdout=subprocess.PIPE, text=True) as monitor:
        time.sleep(0.5)
        for method in ['FullScreen', 'RecordRegion']:
            run('dbus-send', '--session', '--type=method_call', '--dest=' + SERVICE, '/', SERVICE + '.' + method, 'int32:-1')
        time.sleep(1)
        monitor.terminate()
        signals = monitor.communicate(timeout=5)[0]
    for name in ['ScreenshotFailed', 'RecordingFailed']:
        if 'member=' + name not in signals:
            raise AssertionError('a refused D-Bus request did not emit ' + name)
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
    before = library()
    action('RectangularRegionScreenShot')
    wait_for(lambda: focus() in windows(), 'region overlay did not open')
    drag(900, 300, 1200, 500)
    run('xdotool', 'key', 'Return')
    wait_for(lambda: windows() == {viewer} and focus() == viewer and len(library() - before) == 1,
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


def exercise_headless(folder):
    # Without an editor, a direct D-Bus capture replacing a shortcut overlay stays headless.
    time.sleep(1)
    action('RectangularRegionScreenShot')
    wait_for(lambda: len(windows()) > 0, 'region overlay did not open')
    before = set(folder.glob('shot_*'))
    run('dbus-send', '--session', '--type=method_call', '--dest=' + SERVICE, '/', SERVICE + '.FullScreen', 'int32:-1')
    wait_for(lambda: len(set(folder.glob('shot_*')) - before) == 1, 'the D-Bus capture was not saved')
    time.sleep(0.5)
    if windows():
        raise AssertionError('a direct D-Bus capture opened a window')


display = os.environ.get('SPECTACULAR_TEST_DISPLAY')
if not display:
    print('SPECTACULAR_TEST_DISPLAY is not set; skipping')
    sys.exit(SKIP)
if not private_server(display):
    sys.exit('SPECTACULAR_TEST_DISPLAY ' + display + ' is not served by a private Xvfb; refusing to use it')
for name in ('WAYLAND_DISPLAY', 'WAYLAND_SOCKET'):
    os.environ.pop(name, None)
os.environ.update(DISPLAY=display, QT_QPA_PLATFORM='xcb', XDG_SESSION_TYPE='x11')
PRIVATE_BUS = '--on-private-bus'
if sys.argv[-1] != PRIVATE_BUS:
    os.execvp('dbus-run-session', ['dbus-run-session', '--', sys.executable, *sys.argv, PRIVATE_BUS])
binary = Path(sys.argv[1]).resolve(strict=True)
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    os.environ.update(XDG_CONFIG_HOME=tmp + '/config', XDG_DATA_HOME=tmp + '/data', XDG_CACHE_HOME=tmp + '/cache',
                      XDG_STATE_HOME=tmp + '/state')
    for group, key, value in [('General', 'hideWindowDuringCapture', 'false'),
                              ('ImageSave', 'imageSaveLocation', root.as_uri() + '/'),
                              ('ImageSave', 'imageFilenameTemplate', 'shot_<#>')]:
        run('kwriteconfig6', '--file', 'spectacularrc', '--group', group, '--key', key, value)
    for name, color in [('first', 'lightblue'), ('second', 'coral')]:
        run('magick', '-size', '320x240', 'xc:' + color, root / (name + '.png'))
    with subprocess.Popen(['xterm', '-e', 'sleep', '180']) as other:
        try:
            wait_for(lambda: subprocess.call(['xdotool', 'search', '--onlyvisible', '--pid', str(other.pid)],
                                             stdout=subprocess.DEVNULL) == 0, 'fixture did not open')
            terminal = run('xdotool', 'search', '--onlyvisible', '--pid', str(other.pid)).split()[0]
            for arguments, journey in [(['-E', root / 'first.png'], lambda: exercise(root, terminal)),
                                       (['--dbus'], lambda: exercise_headless(root))]:
                with subprocess.Popen([binary, *arguments]) as app:
                    try:
                        journey()
                    finally:
                        app.terminate()
                        app.wait(10)
        finally:
            other.terminate()
print('PASS')
