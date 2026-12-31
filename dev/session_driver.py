"""Pointer, keyboard, windows and captures of a dev/test-session.

A driver script says `from session_driver import *`. Positions are in logical
points of the screen, not in pixels of a 2x capture.
"""

import io
import json
import shutil
import os
import socket
import struct
import subprocess
import time
from pathlib import Path

from PIL import Image

__all__ = [
    "OUT", "Program", "call", "click", "drag", "move", "layer", "press", "scroll", "settle", "shot", "type_text",
    "wait_for", "wait_window", "window", "windows", "time",
]

OUT = Path(os.environ["TEST_SESSION_OUT"])

_socket = socket.socket(socket.AF_UNIX)
_socket.connect(os.environ["WAYFIRE_SOCKET"])

_KEYS = {" ": "SPACE", "\n": "ENTER", "\t": "TAB", ".": "DOT", ",": "COMMA", "-": "MINUS", "=": "EQUAL",
         "/": "SLASH", ";": "SEMICOLON", "'": "APOSTROPHE"}
_MODIFIERS = {"ctrl": "LEFTCTRL", "alt": "LEFTALT", "shift": "LEFTSHIFT", "super": "LEFTMETA"}


def _receive(count):
    data = b""
    while len(data) < count:
        part = _socket.recv(count - len(data))
        if not part:
            raise ConnectionError("the compositor is gone; see wayfire.log")
        data += part
    return data


def call(method, **data):
    """Calls a Wayfire IPC method."""
    message = json.dumps({"method": method, "data": data}).encode()
    _socket.sendall(struct.pack("<I", len(message)) + message)
    answer = json.loads(_receive(struct.unpack("<I", _receive(4))[0]))
    if isinstance(answer, dict) and "error" in answer:
        raise RuntimeError(f"{method}: {answer['error']}")
    return answer


def move(x, y):
    call("stipc/move_cursor", x=x, y=y)


def click(x, y, button="BTN_LEFT", wait=0.35):
    move(x, y)
    time.sleep(0.1)
    call("stipc/feed_button", combo=button, mode="full")
    time.sleep(wait)


def drag(x, y, to_x, to_y, steps=20, button="BTN_LEFT"):
    move(x, y)
    time.sleep(0.1)
    call("stipc/feed_button", combo=button, mode="press")
    for step in range(1, steps + 1):
        move(x + (to_x - x) * step / steps, y + (to_y - y) * step / steps)
        time.sleep(0.016)
    call("stipc/feed_button", combo=button, mode="release")
    time.sleep(0.2)


class _Wheel:
    """A pointer with a wheel, by wlr-virtual-pointer: Wayfire's IPC has none.

    Only the few messages needed, written as the Wayland protocol has them:
    object, size and number of the request, then its arguments.
    """

    def __init__(self):
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.connect(str(Path(os.environ["XDG_RUNTIME_DIR"], os.environ["WAYLAND_DISPLAY"])))
        registry, answer, manager, self.pointer = 2, 3, 4, 5
        self._send(1, 1, struct.pack("<I", registry))
        self._send(1, 0, struct.pack("<I", answer))
        for sender, event, data in self._events(answer):
            if sender != registry or event != 0:
                continue
            number, length = struct.unpack_from("<II", data)
            if data[8:8 + length - 1] == b"zwlr_virtual_pointer_manager_v1":
                name = data[8:8 + (length + 3) // 4 * 4]
                self._send(registry, 0, struct.pack("<II", number, length) + name + struct.pack("<II", 1, manager))
                self._send(manager, 0, struct.pack("<II", 0, self.pointer))
                break
        else:
            raise RuntimeError("the compositor offers no virtual pointer")

    def _send(self, target, request, data=b""):
        self.socket.sendall(struct.pack("<II", target, (8 + len(data)) << 16 | request) + data)

    def _receive(self, count):
        data = b""
        while len(data) < count:
            part = self.socket.recv(count - len(data))
            if not part:
                raise ConnectionError("the compositor is gone; see wayfire.log")
            data += part
        return data

    def _events(self, until):
        """What the compositor sends, up to the answer `until`."""
        while True:
            sender, size = struct.unpack("<II", self._receive(8))
            data = self._receive((size >> 16) - 8)
            if sender == until:
                return
            if sender == 1 and size & 0xffff == 0:
                raise RuntimeError(f"Wayland error: {data!r}")
            yield sender, size & 0xffff, data

    def turn(self, notches, sideways):
        now = int(time.monotonic() * 1000) & 0xffffffff
        step = 1 if notches > 0 else -1
        self._send(self.pointer, 5, struct.pack("<I", 0))
        # One notch is 15 units, in 24.8 fixed point.
        self._send(self.pointer, 7, struct.pack("<IIii", now, int(sideways), step * 15 * 256, step))
        self._send(self.pointer, 4)


_wheel = None


def scroll(notches, sideways=False, wait=0.03):
    """Turns the wheel where the pointer is; more than 0 is down, or right."""
    global _wheel
    _wheel = _wheel or _Wheel()
    for _ in range(abs(notches)):
        _wheel.turn(notches, sideways)
        time.sleep(wait)


def press(combination, wait=0.1):
    """Presses keys together, e.g. "ctrl+shift+n", "escape", "f5"."""
    names = ["KEY_" + _MODIFIERS.get(name, name.upper() if len(name) > 1 else _KEYS.get(name, name.upper()))
             for name in combination.lower().replace("escape", "esc").split("+")]
    for name in names:
        call("stipc/feed_key", key=name, state=True)
    for name in reversed(names):
        call("stipc/feed_key", key=name, state=False)
    time.sleep(wait)


def type_text(text):
    """Types letters, digits and simple punctuation on a US keyboard."""
    for letter in text:
        press(("shift+" if letter.isupper() else "") + letter.lower(), wait=0.02)


def windows():
    return [view for view in call("window-rules/list-views") if view.get("role") == "toplevel"]


def window(text=""):
    """The first window with `text` in its title or application name."""
    for view in windows():
        if text.lower() in f"{view.get('title')} {view.get('app-id')}".lower():
            return view
    return None


def layer(name):
    """A mapped part of the shell by its name: "desktop-panel", "darwinism-dock", "desktop-menu", ..."""
    for view in call("window-rules/list-views"):
        if view.get("app-id") == name and view.get("mapped"):
            return view
    return None


def _screen():
    # Whole and uncompressed is more than ten times faster than scaled down or as PNG.
    return subprocess.run(["grim", "-t", "ppm", "-"], capture_output=True, check=True).stdout


def settle(seconds=15):
    """Waits until the screen has stayed the same for about a second."""
    end = time.monotonic() + seconds
    last, same = None, 0
    while same < 4 and time.monotonic() < end:
        picture = _screen()
        same = same + 1 if picture == last else 0
        last = picture
        time.sleep(0.2)


def wait_for(condition, seconds=10, what="condition"):
    """Waits until condition() gives something, and returns it."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if found := condition():
            return found
        time.sleep(0.05)
    raise TimeoutError(f"no {what} after {seconds} s")


def wait_window(text="", seconds=10):
    found = wait_for(lambda: window(text), seconds, f"window {text!r}")
    time.sleep(0.5)  # its first frame, and any opening animation
    return window(text) or found


def shot(name, region=None):
    """Captures the screen, or (x, y, width, height) in points, to OUT/name.png."""
    path = OUT / f"{name}.png"
    picture = Image.open(io.BytesIO(_screen()))
    if region:
        # Cut here: grim takes whole points only, and a window can be at a half.
        scale = picture.width / call("window-rules/list-outputs")[0]["geometry"]["width"]
        x, y, width, height = (round(value * scale) for value in region)
        picture = picture.crop((x, y, x + width, y + height))
    picture.save(path, compress_level=1)
    print(path)
    return path


class Program:
    """A program of its own inside a session, with fresh settings, ended with stop()."""

    def __init__(self, *command):
        configuration = Path(os.environ["XDG_RUNTIME_DIR"], f"config-{time.monotonic_ns()}")
        shutil.copytree(os.environ["XDG_CONFIG_HOME"], configuration, symlinks=True)
        self.process = subprocess.Popen(command, env=os.environ | {"XDG_CONFIG_HOME": str(configuration)},
                                        stdin=subprocess.DEVNULL)

    def stop(self):
        self.process.terminate()
        try:
            self.process.wait(5)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        wait_for(lambda: not windows(), what="end of the program's windows")
