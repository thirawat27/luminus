"""Much work for a long time: load.py [seconds] [number that says which work comes when]

Windows open and close, each action comes in some order, the settings change all the time, screens come, go and change
their size. Meanwhile it watches the memory, the open files and how fast Luminus answers. What is there at the end may
only be a little more than after the first part.
"""

import os
import random
import subprocess
import sys
import time
import traceback

from luminus import (HOME, Failed, ask, begin, check, close_all, do, get, settings, wait, windows, write)

MOST = 40  # windows
SCREENS = 3
SIZE = "1280x720"
GROWS = 16 << 20  # bytes that may come on top
FILES = 10  # that may come on top. Xwayland comes and goes, and has 5 of them. An open menu has some, too.
SLOW = 3  # seconds for an answer. The computer has other work too.
# These need a word, or a program that is not here, or are the end of the trial.
NOT = ("ask", "end", "each", "if", "kill", "launcher", "lock", "menu", "none", "picture", "picture area", "run",
       "run trusted", "screen add", "terminal", "play", "volume", "microphone", "brightness")


def manager():
    return int(subprocess.run(["pgrep", "-x", "luminus|luminus-plain"], capture_output=True, text=True,
                              check=True).stdout.split()[0])


def worked(number):
    """How many seconds it has had a processor."""
    with open(f"/proc/{number}/stat", encoding="utf-8") as file:
        times = file.read().rsplit(")", 1)[1].split()[11:13]
    return sum(int(time) for time in times) / os.sysconf("SC_CLK_TCK")


def all_actions():
    said = ask("actions").stdout
    found = []
    for line in said.splitlines():
        name = line.strip().split("  ")[0].replace(" [on|off]", "").replace("[on|off]", "").strip()
        name = name.replace("#", str(random.randint(1, 4)))
        if name and not name.startswith(NOT) and ask("do", f"if fullscreen then {name}").returncode == 0:
            found.append(name)
    return found + ["center", "size 50%x50%", "size 900x500", "place 10 10", "workspace 2", "workspace 3", "use foot",
                    "each window do back", "each hidden do go", "each fullscreen do fullscreen off", "zoom off"]


def any_settings():
    return "\n".join([
        f"gap = {random.randint(0, 40)}",
        f"corners = {random.randint(0, 30)}",
        f"titles = {random.choice(['yes', 'no'])}",
        f"title height = {random.randint(20, 60)}",
        f"title text = {random.choice(['no', 'left', 'middle'])}",
        f"font = {random.choice(['Sans 10', 'Serif Bold 7', 'Mono 24'])}",
        f"choice list = {random.choice(['yes', 'no'])}",
        f"title color = #{random.randrange(1 << 24):06x}",
        f"focus = {random.choice(['click', 'pointer'])}",
        f"shadows = {random.choice(['yes', 'no'])}",
        f"animations = {random.choice(['yes', 'no'])}",
        f"workspaces = {random.randint(1, 6)}",
        f"keyboard layout = {random.choice(['us', 'us, th', 'de'])}",
        f"window foot = workspace {random.randint(1, 4)}, {random.choice(['maximize', 'on-top', 'snap left', 'center'])}",
        f"key super+b = {random.choice(['maximize', 'hide', 'snap right'])}",
        f"title left = {random.choice(['', 'menu', 'close, on-top', 'roll, everywhere'])}",
        f"line width = {random.randint(0, 6)}",
        f"edge pull = {random.choice([0, 8, 40])}",
        f"region part = {random.randint(0, 50)}% 0 50% {random.randint(20, 100)}%",
        f"key super+s = {random.choice(['fill region part', 'none'])}",
        f"screen * = margin {random.randint(0, 60)}",
        f"zoom lens = {random.choice([0, 0, 300, 2000])}",
        f"zoom step = {random.randint(105, 300)}",
        f"tearing = {random.choice(['no', 'fullscreen'])}",
        f"remember = {random.choice(['yes', 'no'])}",
        f"sticky keys = {random.choice(['no', 'shift', 'yes'])}",
        f"mouse keys = {random.choice(['yes', 'no'])}",
        f"rest click = {random.choice([0, 200])}",
        f"cursor hide = {random.choice([0, 1])}",
        f"workspace 2 = {random.choice(['Mail', 'Two words'])}",
        f"this line is wrong {random.random()}",
    ]) + "\n"


class Work:
    def __init__(self):
        self.actions = all_actions()
        self.programs = []
        self.settings = ""
        self.slowest = 0.0
        self.done = 0

    def open(self):
        self.programs = [program for program in self.programs if program.poll() is None]
        if len(windows()) < MOST:
            kind = random.choice([["foot", "sleep", "3000"]] * 5 + [["xterm", "-e", "sleep", "3000"]])
            self.programs.append(begin(*kind))

    def settle(self):
        """Until each program that still runs has its window. On a slow computer one can come after all were closed."""
        def ready():
            self.programs = [program for program in self.programs if program.poll() is None]
            return len(windows()) >= len(self.programs)
        wait("each program has its window", ready, 60)

    def close(self):
        there = windows()
        if there:
            do(f"use {random.choice(there)['id']}, close")

    def crash(self):
        if self.programs:
            random.choice(self.programs).kill()

    def act(self):
        there = windows()
        what = ", ".join(random.choices(self.actions, k=random.randint(1, 3)))
        if there and random.random() < 0.7:
            ask("do", f"use {random.choice(there)['id']}")
        number = manager()
        begin_at, worked_at = time.monotonic(), worked(number)
        ask("do", what)
        get("screens")
        needed, own = time.monotonic() - begin_at, worked(number) - worked_at
        if needed > max(self.slowest, 1):
            sizes = ", ".join(f"{screen['width']}x{screen['height']}" for screen in get("screens"))
            print(f"   {needed:.2f} s for \"{what}\" after {self.done} things, with {len(there)} windows on {sizes}. "
                  f"Luminus worked for {own:.2f} s of it", flush=True)
            print("   settings: " + self.settings.replace("\n", "; "), flush=True)
        self.slowest = max(self.slowest, needed)

    def change(self):
        self.settings = any_settings()
        settings(self.settings)

    def type(self):
        write("-M", "logo", "-k", random.choice(["Left", "Right", "Up", "Down", "t", "d", "s", "Tab", "1", "2", "b"]), "-m",
              "logo")
        write("some words")

    def screens(self):
        name = random.choice(get("screens"))["name"]
        size, scale = random.choice(["1280x720", "1920x1080", "800x600", "720x1280"]), random.choice(["1", "1.5", "2"])
        subprocess.run(["wlr-randr", "--output", name, "--custom-mode", size, "--scale", scale], check=False, timeout=20,
                       stderr=subprocess.DEVNULL)
        if len(get("screens")) < SCREENS:
            ask("do", "screen add")

    def picture(self):
        ask("do", "screens on")  # A screen that sleeps has none, and grim waits for it.
        subprocess.run(["grim", f"{HOME}/load.png"], check=False, timeout=20, stderr=subprocess.DEVNULL)

    def go_on(self, until):
        kinds = [self.act] * 30 + [self.open] * 6 + [self.close] * 5 + [self.crash, self.change, self.type, self.screens,
                                                                         self.picture]
        while time.monotonic() < until:
            random.choice(kinds)()
            self.done += 1


def kind_of(words):
    """Which part of the memory a line of smaps begins. The C library has one heap of its own for each thread, which
    begins at a multiple of 64 MB, and what draws without a card makes code there while it runs."""
    if len(words) > 5:
        return words[5]
    if "x" in words[1]:
        return "code made here"
    return "heap of a thread" if int(words[0].split("-")[0], 16) % (64 << 20) == 0 else "without a name"


def own_memory(number):
    """All that it has written itself, and in the log what needs the most of it. What it has only read from a library
    is not its own: the same pages count or not, only because Xwayland has that library open at this moment, too."""
    parts, name, pieces = {}, "", []
    with open(f"/proc/{number}/smaps", encoding="utf-8") as file:
        for line in file:
            words = line.split()
            if not words[0].endswith(":"):
                name = kind_of(words)
            elif words[0] == "Private_Dirty:":
                size = int(words[1]) << 10
                parts[name] = parts.get(name, 0) + size
                if size > 1 << 20 and not name.startswith("/"):
                    pieces.append((size, name))
    most = sorted(parts.items(), key=lambda part: -part[1])[:8]
    print("   " + ", ".join(f"{name.rsplit('/', 1)[-1]} {size / (1 << 20):.1f}" for name, size in most), flush=True)
    # A picture of the whole screen is one large piece, and so it is seen how many of them there are.
    sizes = [f"{size / (1 << 20):.1f} {name}" for size, name in sorted(pieces, reverse=True)]
    print("   large pieces: " + ", ".join(sizes), flush=True)
    return sum(parts.values())


def own_files(number):
    """How many are open, and in the log of which kind."""
    kinds = {}
    for name in os.listdir(f"/proc/{number}/fd"):
        try:
            kind = "".join(sign for sign in os.readlink(f"/proc/{number}/fd/{name}") if not sign.isdigit())
        except FileNotFoundError:
            continue  # It was only there for a moment.
        kinds[kind] = kinds.get(kind, 0) + 1
    print("   " + ", ".join(f"{kind} {count}" for kind, count in sorted(kinds.items(), key=lambda one: -one[1])), flush=True)
    return sum(kinds.values())


def state(number):
    """The memory that is its own, and its open files, when no window is there and the screen is as in the beginning."""
    settings("")
    close_all()
    while len(get("screens")) > 1:
        do("screen remove")
    # Without a card that draws, the pictures of a screen are in this memory, and those of a large one need more.
    subprocess.run(["wlr-randr", "--output", get("screens")[0]["name"], "--custom-mode", SIZE, "--scale", "1",
                    "--transform", "normal"], check=True, timeout=20)
    # Some of what programs had goes a little after them. What is lost never goes, however long this looks.
    seen = []
    for _ in range(5):
        time.sleep(1)
        seen.append(own_memory(number))
    return min(seen), own_files(number)


def drawn(number, lens):
    """How long Luminus works for one picture of the whole screen below this lens."""
    settings(f"screen * = size 1920x1080\nanimations = no\nzoom step = 200\nzoom lens = {lens}\n")
    do("zoom off, zoom in")
    before, count = 0, 0
    # The system counts in steps of 0.01 seconds, so a fast computer has to draw more often.
    while count < 6 or worked(number) - before < 0.4:
        if count == 0:
            do("pointer screen 50 300")  # What it needs only once is there after this.
            get("screens")
            before = worked(number)
        do(f"pointer screen {100 + 40 * (count % 40)} 300")
        get("screens")
        time.sleep(0.03)  # for the picture
        count += 1
    needed = (worked(number) - before) / count
    do("zoom off")
    return needed


def glass(number):
    """Below a lens as large as the screen is no more to draw than without one, for nobody sees what it hides."""
    none, large = drawn(number, 0), drawn(number, 3000)
    print(f"a picture without a lens needs {none:.4f} s, below one as large as the screen {large:.4f} s", flush=True)
    check(large < none * 1.3, "what a lens hides is drawn too")


def main():
    seconds = int(sys.argv[1]) if len(sys.argv) > 1 else 120
    seed = int(sys.argv[2]) if len(sys.argv) > 2 else random.randrange(1 << 30)
    print(f"{seconds} seconds with the number {seed}", flush=True)
    random.seed(seed)
    wait("Luminus answers", lambda: ask("get", "screens").returncode == 0)
    number, work = manager(), Work()
    print(f"{len(work.actions)} actions", flush=True)
    glass(number)
    parts = max(4, seconds // 300)
    before = None
    for part in range(parts):
        work.go_on(time.monotonic() + seconds / parts)
        check(manager() == number, "Luminus has ended")
        work.settle()
        own, files = state(number)
        print(f"{part + 1}/{parts}: {work.done} things done, {own / (1 << 20):.1f} MB, {files} files, slowest answer "
              f"{work.slowest:.2f} s", flush=True)
        if before is None:
            before = own, files  # What it loads only once is there now.
    check(work.slowest < SLOW, f"an answer took {work.slowest:.2f} seconds")
    check(own - before[0] < GROWS, f"it needs {(own - before[0]) >> 20} MB more than after the first part")
    check(files <= before[1] + FILES, f"it has {files - before[1]} more open files than after the first part")


if __name__ == "__main__":
    said = "right"
    try:
        main()
    except (Failed, subprocess.SubprocessError, OSError) as wrong:
        traceback.print_exc()
        said = f"wrong: {wrong}"
    print(said, flush=True)
    with open(f"{HOME}/result", "w", encoding="utf-8") as result:
        result.write(said)
