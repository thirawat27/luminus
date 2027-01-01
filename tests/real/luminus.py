"""What the trials with real programs share: Luminus with a screen that nobody sees, and ways to look at it and to type.

It runs as a program that Luminus trusts, so it may take pictures of the screen and type as a person does.
"""

import json
import os
import subprocess
import time

HOME = os.environ["HOME"]
SETTINGS = f"{HOME}/.config/luminus/luminus.conf"
USUAL = "workspaces = 4\nscreen * = size 1280x720\n"


class Failed(Exception):
    pass


class LeftOut(Exception):
    """What cannot be tried on this computer."""


def check(right, what):
    if not right:
        raise Failed(what)


def wait(what, ready, seconds=20):
    """Until `ready` says something that counts, which is given back."""
    end = time.monotonic() + seconds
    while True:
        said = ready()
        if said:
            return said
        if time.monotonic() > end:
            raise Failed(f"waited {seconds} seconds for: {what}")
        time.sleep(0.1)


def ask(*words):
    return subprocess.run(["luminus", *words], capture_output=True, text=True, timeout=20, check=False)


def do(what):
    said = ask("do", what)
    check(said.returncode == 0, f"luminus do {what}: {said.stderr or said.stdout}")


def get(what):
    said = ask("get", what)
    check(said.returncode == 0, f"luminus get {what}: {said.stderr}")
    return json.loads(said.stdout)


def windows(program=None):
    return [one for one in get("windows") if program is None or program.lower() in one["program"].lower()]


def window(program, seconds=20):
    return wait(f"a window of {program}", lambda: windows(program), seconds)[0]


def settings(text):
    beside = SETTINGS + ".new"
    with open(beside, "w", encoding="utf-8") as file:
        file.write(USUAL + text)
    os.rename(beside, SETTINGS)
    time.sleep(0.5)


def begin(*words, **more):
    log = open(f"{HOME}/programs.log", "ab")  # It stays open for the program.
    log.write(f"--- {' '.join(words)}\n".encode())
    log.flush()
    return subprocess.Popen(words, stdout=log, stderr=log, stdin=subprocess.DEVNULL, **more)


def end(*programs):
    for program in programs:
        program.terminate()
    for program in programs:
        try:
            program.wait(10)
        except subprocess.TimeoutExpired:
            program.kill()
            program.wait()


def close_all():
    for one in windows():
        do(f"use {one['id']}, close")
    try:
        wait("no window is left", lambda: not windows())
    except Failed as wrong:
        raise Failed(f"{wrong}. These are there: {windows()}") from wrong


def write(*words):
    """Types as a person: a text, or -k with the name of a key, or -M and -m with one that is held and let go."""
    subprocess.run(["wtype", "-d", "20", *words], check=True, timeout=30)


class Picture:
    """What the screen shows, as rows of red, green and blue."""

    def __init__(self):
        said = subprocess.run(["grim", "-t", "ppm", "-"], capture_output=True, timeout=20, check=True).stdout
        kind, size, _most, self.dots = said.split(b"\n", 3)
        check(kind == b"P6", "a picture of the screen")
        self.width, self.height = map(int, size.split())

    def dot(self, x, y):
        at = 3 * (y * self.width + x)
        return tuple(self.dots[at:at + 3])

    def colors(self, x, y, width, height):
        """How many colors there are in this part."""
        return len({self.dot(across, down) for down in range(y, y + height, 3) for across in range(x, x + width, 3)})


def seen(one):
    """The colors in a window, so that one that stays empty is found."""
    now = next(other for other in windows() if other["id"] == one["id"])
    picture = Picture()
    left, top = max(0, now["x"]), max(0, now["y"])
    width, height = min(now["width"], picture.width - left), min(now["height"], picture.height - top)
    return picture.colors(left, top, width, height)


def there(path):
    return os.path.exists(path)


def read(path):
    try:
        with open(path, encoding="utf-8") as file:
            return file.read()
    except FileNotFoundError:
        return ""
