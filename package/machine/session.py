"""A session of Luminus from the login screen to its end, in a virtual machine: session.py <folder> [word]...
See machine.sh. Each step does what a person does, and looks at the picture on the screen."""
import glob
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
import time
import traceback

from machine import FAST, SLOWER, Failure, Machine, until

PERSON = PASSWORD = "live"
RED, BLUE = (200, 30, 40), (30, 60, 200)
BAR = (0x1d, 0x22, 0x30)  # see style.css of the image
DO = "export LUMINUS_SOCKET=$(ls $XDG_RUNTIME_DIR/luminus-*.sock); luminus "
steps = []


def step(words):
    def add(function):
        steps.append((words, function))
        return function
    return add


def check(good, words):
    if not good:
        raise Failure(words)


class Session:
    def __init__(self, folder, words):
        images = glob.glob(folder + "/try-luminus-*.iso")
        check(len(images) == 1, "there has to be one image in " + folder)
        self.folder, self.words, self.program = folder + "/machine", words, "luminus-plain"
        shutil.rmtree(self.folder, ignore_errors=True)
        os.makedirs(self.folder)
        self.work = tempfile.mkdtemp()
        card, display = "virtio-vga", "none"
        if "--3d" in words:
            self.program = "luminus"
            card, display = "virtio-vga-gl", os.environ.get("LUMINUS_DISPLAY", "egl-headless")
        self.machine = Machine(images[0], self.work, "--bios" in words, card, display)
        self.disk = self.sum()
        self.pictures = 0

    def sum(self):
        with open(self.work + "/disk", "rb") as file:
            return hashlib.file_digest(file, "sha256").hexdigest()

    def keep(self, name, head=0):
        """Puts a picture into the folder for people."""
        self.pictures += 1
        picture = self.machine.look(head)
        picture.save("%s/%02d-%s.png" % (self.folder, self.pictures, name))
        return picture

    def root(self, command):
        return self.machine.ask(command)[1]

    def person(self, command):
        good, said = self.machine.ask(command, PERSON)
        check(good, "%s: %s" % (command, said))
        return said

    def text(self, console):
        """What stands on a console, as somebody reads it."""
        return self.root("iconv -c -f UTF-32LE -t UTF-8 < /dev/vcsu%d" % console)

    def console(self):
        return self.root("cat /sys/class/tty/tty0/active").strip()

    def windows(self):
        return json.loads(self.person(DO + "get windows"))

    def screens(self):
        return json.loads(self.person(DO + "get screens"))

    def window(self, name):
        for window in self.windows():
            if window["title"] == name:
                return window
        return None

    def title(self, name):
        """A place on the title of a window."""
        window = self.window(name)
        return window["x"] + 60, window["y"] - 12

    def seen(self, color, head=0):
        """The place of a color once it does not change any more."""
        last = [None]

        def same():
            before, last[0] = last[0], self.machine.look(head).box(color)
            return last[0] if last[0] == before else None
        return until("something with the color %s has to be seen" % (color,), same)

    def fits(self, name, color, slack=12):
        """The window has to be where Luminus says it is. Its corners are round, and a terminal has a small edge."""
        def right():
            window, box = self.window(name), self.machine.look().box(color)
            want = (window["x"], window["y"], window["width"], window["height"])
            return box and all(abs(a - b) <= slack for a, b in zip(box, want)) and window
        return until("the picture of %s has to be where Luminus says" % name, right)

    def terminal(self, name, color):
        """Opens one as a person does, and fills it with a color by typing."""
        before = len(self.windows())
        self.machine.keys("meta_l", "ret")
        until("Super+Return has to open a terminal",
              lambda: len(self.windows()) > before and self.windows()[0]["active"], 60)
        # It writes the title, and goes on so that nobody writes another one.
        self.root("printf %%s "
                  "'printf \"\\033]0;%s\\007\\033]11;#%02x%02x%02x\\007\\033[?25l\\033[2J\"; exec cat' > /tmp/%s"
                  % ((name,) + color + (name,)))
        self.machine.write("sh /tmp/%s\n" % name)
        until("typing has to reach the terminal", lambda: self.window(name), 60)
        return self.seen(color)


@step("The login screen appears")
def login_screen(s):
    if "--without-driver" in s.words:
        # This letter takes the second line of the menu, and does nothing before it is there.
        s.machine.begin_questions(lambda: s.machine.keys("d"))
        check("nomodeset" in s.root("cat /proc/cmdline"), "it is not the second line of the menu")
    else:
        s.machine.begin_questions()
    until("the login screen has to come", lambda: "Name: live" in s.text(7), 120)
    until("it has to be seen", lambda: s.machine.look().colors() > 1)
    s.keep("login")
    check(s.console() == "tty7", "it is on " + s.console())


@step("Luminus is chosen there, and somebody logs in")
def login(s):
    # Takes away what was typed too early. A console takes Escape for the beginning of the next key when that comes at
    # once, so wait until the login screen has understood it.
    s.machine.write("x")
    until("the login screen has to take a letter", lambda: re.search("Username: \\S*x", s.text(7)))
    s.machine.keys("esc")
    until("Escape has to empty the name", lambda: re.search("Username: +[^ x]", s.text(7)))
    # The other one first, so that it is really the choice that counts.
    for name, key in (("Luminus without effects", "down"), ("Luminus", "up")):
        s.machine.keys("f3")
        until("F3 has to show the sessions", lambda: "Change session" in s.text(7))
        s.keep("sessions")
        s.machine.keys(key)
        s.machine.keys("ret")
        until("it has to take " + name, lambda: re.search("CMD %s *$" % name, s.text(7)))
    s.machine.write(PERSON + "\n")
    until("it has to ask for the password", lambda: "Password:" in re.sub("Password: live", "", s.text(7)))
    s.machine.write(PASSWORD + "\n")
    until("Luminus has to start", lambda: s.machine.ask("pgrep -x 'luminus|luminus-plain'")[0], 60)
    until("it has to answer", lambda: s.machine.ask(DO + "get screens", PERSON)[0], 60)
    # An empty screen of Luminus has a color, but not black.
    until("it has to be seen", lambda: s.machine.look().dot(640, 790) != (0, 0, 0))
    print("    " + s.root("journalctl -b -o cat | grep -E 'OpenGL is drawn|Going on with' | cut -c 1-160").strip()
          .replace("\n", "\n    "))
    s.keep("session")


@step("The right one of both programs runs, and not as root")
def who(s):
    said = s.root("ps -o user=,comm= -C luminus,luminus-plain").split()
    check(said == [PERSON, s.program], "there is " + " ".join(said))


@step("The bar is there, and only once")
def bar(s):
    box = s.seen(BAR)
    count = s.root("pgrep -c -x waybar").strip()
    check(count == "1", "it runs %s times" % count)
    # With two of them it is twice as high.
    check(box[:3] == (0, 0, 1280) and box[3] < 40, "it is not one line at the top: %s" % (box,))


@step("Super+Return opens a terminal, and typing reaches it")
def terminal(s):
    s.terminal("red", RED)
    s.fits("red", RED)
    s.keep("terminal")


@step("A click goes to the window below the pointer")
def click(s):
    s.terminal("blue", BLUE)
    check(s.window("blue")["active"], "the new window is not the active one")
    before = s.window("blue")
    # So that some of the red one is seen beside it.
    x, y = s.title("blue")
    s.machine.drag(x, y, x + 100, y + 50)
    until("the title has to move the window", lambda: s.window("blue")["x"] >= before["x"] + 99)
    s.fits("blue", BLUE)
    red = s.window("red")
    s.machine.click(red["x"] + 20, red["y"] + red["height"] // 2)
    until("the click has to reach the red window", lambda: s.window("red")["active"])
    s.keep("click")


@step("The title moves a window as far as the pointer goes")
def drag(s):
    before = s.window("red")
    x, y = s.title("red")
    # Not as far down as the blue one, for its edges hold what comes near: see `edge pull`.
    s.machine.drag(x, y, x - 90, y + 25)

    def followed():
        # The tablet has a grid of its own, so it may be one point beside it.
        now = s.window("red")
        return abs(now["x"] - before["x"] + 90) <= 1 and abs(now["y"] - before["y"] - 25) <= 1
    until("the window has to follow as far", followed)
    beside = abs(s.window("red")["y"] - s.window("blue")["y"])
    check(beside > 12, "it is so near to the blue one that its edges may have held it")
    s.fits("red", RED)
    s.keep("drag")


@step("A mouse with Super moves one, too")
def mouse(s):
    before = s.window("blue")
    super_key = {"type": "qcode", "data": "meta_l"}
    s.machine.point(before["x"] + before["width"] - 40, before["y"] + 40)
    s.machine.send({"type": "key", "data": {"down": True, "key": super_key}})
    # Nothing says when the key is known, and the button comes from another device, so it could be faster.
    time.sleep(0.3 * SLOWER)
    s.machine.button(True)
    # This is another mouse, so wait until the button is known.
    until("the button has to reach the blue window", lambda: s.window("blue")["active"])
    for _ in range(20):
        s.machine.push(-3, -1)
    until("the window has to go to the upper left", lambda: s.window("blue")["x"] < before["x"]
          and s.window("blue")["y"] < before["y"])
    s.machine.button(False)
    s.machine.send({"type": "key", "data": {"down": False, "key": super_key}})
    s.fits("blue", BLUE)


@step("A finger chooses a window")
def finger(s):
    red = s.window("red")
    s.machine.tap(red["x"] + 20, red["y"] + 20)
    until("the finger has to reach the red window", lambda: s.window("red")["active"])


@step("The menu of a window is there, and does what is typed")
def menu(s):
    before = s.window("red")
    x, y = before["x"] + 100, before["y"] + 60
    for typed, fills in (("fill the", True), ("as large", False)):
        s.machine.keys("alt", "spc")
        # It lies over the upper left corner of the window.
        until("the menu has to be seen", lambda: s.machine.look().dot(x, y) != RED)
        s.keep("menu")
        s.machine.write(typed + "\n")
        until("its line has to count", lambda: s.window("red")["maximized"] == fills)
        x, y = 100, 100
    s.fits("red", RED)
    now = s.window("red")
    check(all(now[name] == before[name] for name in ("x", "y", "width", "height")), "it has another place now")


@step("Super+Left takes the left half")
def snap(s):
    s.machine.click(s.window("blue")["x"] + s.window("blue")["width"] - 20, s.window("blue")["y"] + 200)
    until("the click has to reach the blue window", lambda: s.window("blue")["active"])
    s.machine.keys("meta_l", "left")
    until("it has to be at the left", lambda: s.window("blue")["x"] < 20 and 560 < s.window("blue")["width"] <= 640)
    s.fits("blue", BLUE)
    s.keep("half")


@step("Print keeps a picture of what is seen")
def picture(s):
    s.machine.keys("print")
    find = "ls ~/Pictures/*.png"
    until("there has to be a file", lambda: s.machine.ask(find, PERSON)[0], 60)
    # Behind 16 bytes stands how large it is.
    size = until("it has to have a picture in it",
                 lambda: s.person("od -An -tx1 -j 16 -N 8 ~/Pictures/*.png 2> /dev/null || true"))
    check(size.split() == ["00", "00", "05", "00", "00", "00", "03", "20"], "it is not 1280x800: " + size)


@step("Super+L locks with swaylock, and the password opens it")
def lock(s):
    s.machine.keys("meta_l", "l")
    until("swaylock has to run", lambda: s.machine.ask("pgrep -x swaylock")[0], 60)
    until("nothing else may be seen", lambda: not s.machine.look().box(BLUE) and not s.machine.look().box(RED))
    s.keep("locked")
    # Luminus hides everything at once, and it is black until swaylock is there and shows its white. Nobody hears of a
    # key in between.
    until("swaylock has to be seen", lambda: s.machine.look().dot(640, 400) == (255, 255, 255), 60)
    # swaylock takes no Enter while it looks at the last password, and keeps the letters. So wait each time until it has
    # shown that it is wrong, and shows nothing again.
    for name, wrong in (("a key that opens a terminal", lambda: s.machine.keys("meta_l", "ret")),
                        ("a wrong password", lambda: s.machine.write("wrong\n"))):
        until("the locked screen has to be empty", lambda: s.machine.look().colors() == 1)
        wrong()
        until("swaylock has to answer to " + name, lambda: s.machine.look().colors() > 1)
        until("swaylock has to be ready again", lambda: s.machine.look().colors() == 1)
        check(s.machine.ask("pgrep -x swaylock")[0], name + " has opened it")
        check(len(s.windows()) == 2, name + " did something while it was locked")
    s.machine.write(PASSWORD + "\n")
    until("the password has to open it", lambda: not s.machine.ask("pgrep -x swaylock")[0], 60)
    s.fits("blue", BLUE)


@step("Ctrl+Alt+F2 leads to another console, and Ctrl+Alt+F7 back")
def consoles(s):
    s.machine.keys("ctrl", "alt", "f2")
    until("the console has to change", lambda: s.console() == "tty2")
    until("somebody has to be able to log in there", lambda: "login:" in s.text(2), 60)
    until("Luminus may not be seen", lambda: not s.machine.look().box(BLUE))
    s.keep("console")
    s.machine.keys("ctrl", "alt", "f7")
    until("it has to change back", lambda: s.console() == "tty7")
    s.fits("blue", BLUE)
    s.machine.keys("meta_l", "right")
    until("the keys have to work again", lambda: s.window("blue")["x"] >= 640)
    s.fits("blue", BLUE)


@step("A second screen comes and goes")
def second(s):
    first = s.screens()[0]["name"]
    s.machine.second_screen(1024, 768)
    until("Luminus has to see it", lambda: len(s.screens()) == 2)
    until("it has to show something", lambda: s.machine.look(1).colors() > 1)
    s.person(DO + "do use blue, screen take next")
    until("the window has to go there", lambda: s.window("blue")["screen"] not in (None, first))
    until("it has to be seen there", lambda: s.machine.look(1).box(BLUE))
    s.keep("second-screen", 1)
    s.machine.second_screen(0, 0)
    until("Luminus has to see that it is gone", lambda: len(s.screens()) == 1)
    until("the window has to come back", lambda: s.window("blue")["screen"] == first)
    s.seen(BLUE)
    s.keep("first-screen-again")


@step("Nobody can reach the system over the network")
def ports(s):
    said = s.root("ss -H -l -n -t -u")
    # Only what asks for an address.
    ours = [line for line in said.splitlines() if not re.search(r"(127\.0\.0\.1|\[::1\]|:68|:546)\b.* ", line)]
    check(not ours, "there is something: %s" % ours)


@step("The report has what is needed, and nothing private")
def report(s):
    said = s.person("export WAYLAND_DISPLAY=$(cd $XDG_RUNTIME_DIR; ls wayland-? | head -n 1); " + DO +
                    "get screens > /dev/null; luminus-report")
    with open(s.folder + "/report.txt", "w") as file:
        file.write(said)
    for word in ("Kernel: 6", "virtio", "It runs as: " + s.program, "1280x800", "OpenGL is drawn by"):
        check(word in said, "the report does not have: " + word)


@step("Ending it leads back to the login screen")
def end(s):
    s.person(DO + "do end")
    until("Luminus has to end", lambda: not s.machine.ask("pgrep -x 'luminus|luminus-plain'")[0])
    until("the login screen has to come back", lambda: "Name: live" in s.text(7) and s.console() == "tty7", 60)
    until("it has to be seen", lambda: not s.machine.look().box(BLUE) and s.machine.look().colors() > 1)
    s.keep("login-again")


@step("Luminus has nothing to complain about")
def journal(s):
    said = s.root("journalctl -b -o cat -t luminus")
    check("Programs may come to" in said, "its log is not in the journal")
    lines = said.splitlines()
    # Without a card that draws it says so and goes on as luminus-plain. And a slow computer is no fault of Luminus.
    usual = ["your system is too slow"] + (["Cannot draw on this computer"] if s.program == "luminus-plain" else [])
    wrong = []
    for at, line in enumerate(lines):
        if "[ERROR]" not in line or any(words in line for words in usual):
            continue
        # Whoever goes to another console loses the card first, and hears of it afterwards. Then wlroots cannot switch
        # the screens off any more. That is so at this moment only, and only if they come back.
        left = "Failed to disable CRTC" in line and "DRM FD paused" in lines[at - 1]
        if not left or not any("Modesetting with" in later for later in lines[at:]):
            wrong.append(line)
        else:
            lines[at] = lines[at - 1]  # for the next screen
    check(not wrong, "\n    ".join(["it says:"] + wrong))
    crashed = s.root("journalctl -b -o cat -k | grep -E 'luminus.*(segfault|trap)'")
    check(not crashed, crashed)


@step("The disk in the computer is as it was")
def untouched(s):
    said = s.root("cat /proc/swaps; findmnt -n -o SOURCE | grep nvme")
    check("nvme" not in said, "the disk is used: " + said)
    s.machine.order("human-monitor-command", **{"command-line": "commit all"})
    check(s.sum() == s.disk, "something was written to it")


def restore(s):
    """Makes the session such as the next step expects it after one that went wrong: nothing is held, nothing is locked,
    and Luminus is seen."""
    for name in ("meta_l", "ctrl", "alt", "shift"):
        s.machine.send({"type": "key", "data": {"down": False, "key": {"type": "qcode", "data": name}}})
    s.machine.button(False)
    if s.console() != "tty7":
        s.root("chvt 7")
    # To swaylock this means that the right password has come. Its other process, which only looks at passwords, would die
    # of it and leave the screens locked. The one that waits for this signal has its bit in what it catches.
    s.root("for one in $(pgrep -x swaylock); do caught=$(sed -n 's/^SigCgt:[[:space:]]*//p' /proc/$one/status);"
           " [ $((0x$caught & 512)) = 0 ] || kill -USR1 $one; done; pkill -x fuzzel")
    until("nothing may lock the screens", lambda: not s.machine.ask("pgrep -x swaylock")[0])
    for name, color in (("red", RED), ("blue", BLUE)):
        if not s.window(name):
            s.terminal(name, color)


SHORT = (login_screen, login, who, bar, terminal, end, journal, untouched)


def main(folder, *words):
    print("With /dev/kvm" if FAST else "Without /dev/kvm: this takes long", flush=True)
    session = Session(folder, words)
    failed = 0
    try:
        for name, function in steps:
            if "--only-start" in words and function not in SHORT:
                continue
            begin = time.monotonic()
            try:
                note = function(session)
                print("ok     %s (%d s)%s" % (name, time.monotonic() - begin, "\n       " + note if note else ""),
                      flush=True)
            except Exception as error:  # Also what the test itself does wrong: the pictures say more than its end.
                failed += 1
                print("FAILED %s\n       %s" % (name, error), flush=True)
                if not isinstance(error, Failure):
                    traceback.print_exc()
                try:
                    session.keep("failed")
                except Exception:
                    break
                if function in (login_screen, login):
                    break
                if function in (end, journal, untouched):
                    continue  # there is no session any more
                try:
                    restore(session)
                except Exception as error:
                    print("       The steps after it were NOT TRIED: %s" % error, flush=True)
                    break
    finally:
        try:
            with open(session.folder + "/journal.txt", "w") as file:
                file.write(session.machine.ask("journalctl -b --no-hostname", seconds=60)[1])
        except Exception as error:
            print("There is no journal: %s" % error)
        session.machine.end()
        shutil.copy(session.work + "/qemu.log", session.folder)
        shutil.rmtree(session.work)
    print("All is well" if not failed else "%d went wrong. See %s" % (failed, session.folder))
    return 1 if failed else 0


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main(*sys.argv[1:]))
