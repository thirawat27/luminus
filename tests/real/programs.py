"""Uses Luminus with real programs, as a person does: programs.py [trial]...

package/programs.sh starts it, in a container. Each trial stands for itself, and all run also when one fails.
"""

import os
import shutil
import subprocess
import sys
import time
import traceback

from luminus import (HOME, Failed, LeftOut, Picture, ask, begin, check, close_all, do, end, get, read, seen, settings,
                     there, wait, window, windows, write)

HERE = os.path.dirname(os.path.abspath(__file__))


def fills(one):
    now = next(other for other in windows() if other["id"] == one["id"])
    return now if now["maximized"] and now["width"] >= 1200 else None


def used(name, *words, colors=8, seconds=30):
    """Opens it, looks whether it draws, and gives it other sizes."""
    begin(*words)
    one = window(name, seconds)
    wait(f"{name} draws", lambda: seen(one) >= colors, seconds)
    do(f"use {one['id']}, maximize on")
    wait(f"{name} fills the screen", lambda: fills(one))
    do("maximize off")
    do("snap left")
    wait(f"{name} has half of the screen", lambda: windows(name)[0]["width"] < 1000)  # Some need more.
    wait(f"{name} draws on the half", lambda: seen(one) >= colors)
    do("snap left")
    return one


def try_foot():
    used("foot", "foot", colors=3)
    write("echo written here > ~/foot.txt", "-k", "Return")
    wait("what was typed", lambda: read(f"{HOME}/foot.txt") == "written here\n")
    # From one program to the other, through the clipboard and with the middle of a mouse.
    subprocess.run(["wl-copy", "echo copied > ~/copied.txt"], check=True, timeout=10)
    write("-M", "ctrl", "-M", "shift", "-k", "v", "-m", "shift", "-m", "ctrl", "-k", "Return")
    wait("what was copied", lambda: read(f"{HOME}/copied.txt") == "copied\n")


def try_gtk4():
    used("gtk", "gtk4-demo")


def try_gtk3():
    used("gtk", "gtk3-demo")


def try_qt():
    text = f"{HOME}/qt.txt"
    used("featherpad", "featherpad", text, colors=6)
    write("from Qt")
    write("-M", "ctrl", "-k", "s", "-m", "ctrl")
    wait("the text is kept", lambda: read(text).startswith("from Qt"))


def try_firefox():
    page = f"{HOME}/page.html"
    with open(page, "w", encoding="utf-8") as file:
        file.write("<title>trial</title><body style='background:#208040'><input autofocus oninput='document.title=value'>")
    begin("firefox", "--no-remote", page)
    one = window("firefox", 90)
    wait("the page is there", lambda: "trial" in windows("firefox")[0]["title"], 60)
    do(f"use {one['id']}, maximize on")
    wait("the page is seen", lambda: Picture().dot(900, 500) == (0x20, 0x80, 0x40), 30)
    write("typed")
    wait("the page gets the keys", lambda: "typed" in windows("firefox")[0]["title"])
    write("-k", "F11")
    wait("it fills the whole screen", lambda: windows("firefox")[0]["fullscreen"])
    write("-k", "F11")
    wait("and not any more", lambda: not windows("firefox")[0]["fullscreen"])


def try_x11():
    used("xterm", "xterm", colors=2)
    # Every wtype is a keyboard with other keys, and Xwayland tells of them only with the first one that is pressed.
    write("-k", "Shift_L", "-s", "500", "echo written there > ~/xterm.txt", "-k", "Return")
    wait("what was typed", lambda: read(f"{HOME}/xterm.txt") == "written there\n")


def try_film():
    begin("mpv", "--no-config", "--no-audio", "--vo=wlshm", "--loop", "av://lavfi:testsrc=size=640x360:rate=30")
    one = window("mpv")
    wait("the film is seen", lambda: seen(one) > 20)
    do("fullscreen")
    wait("it fills the screen", lambda: windows("mpv")[0]["fullscreen"])
    first = Picture().dots
    wait("it goes on", lambda: Picture().dots != first)


def try_desktop():
    """A bar, a wallpaper and a message."""
    parts = [begin("swaybg", "-c", "#804020")]
    wait("the wallpaper", lambda: Picture().dot(640, 600) == (0x80, 0x40, 0x20))
    parts.append(begin("waybar"))
    wait("the bar", lambda: Picture().dot(640, 5) != (0x80, 0x40, 0x20))
    begin("foot")
    one = window("foot")
    do("maximize on")
    # The bar keeps its place, and the title lies below it.
    check(wait("the window fills the rest", lambda: fills(one))["y"] >= 50, "the window goes below the bar")
    do("hide")
    parts.append(begin("mako"))
    time.sleep(1)
    before = Picture().dots
    subprocess.run(["notify-send", "A message", "with words"], check=True, timeout=10)
    wait("the message", lambda: Picture().dots != before)
    end(*parts)
    check(not [part for part in parts if part.returncode not in (0, -15, 143)], "one of them has crashed")


def try_launcher():
    do("launcher")
    time.sleep(2)
    write("foot")
    time.sleep(1)
    write("-k", "Return")
    window("foot")


def choose(what, line, launcher):
    """Types a part of a line into the menu that the action shows, and takes it."""
    before = Picture().dots
    do(what)
    if launcher:
        wait("the list is there", lambda: running("fuzzel"))
    else:
        wait("the menu is there", lambda: Picture().dots != before)
    time.sleep(1)
    write(line)
    time.sleep(0.5)
    write("-k", "Return")
    if launcher:
        wait("the list is gone", lambda: not running("fuzzel"))
    else:
        check(not running("fuzzel"), "another program has shown the menu")


def try_menu():
    """Those of Luminus itself, and the same lines in the list of another program."""
    for launcher in (False, True):
        use_menus(launcher)


def use_menus(launcher):
    kind = f"menus = {'launcher' if launcher else 'own'}\n"
    settings(kind)
    begin("foot")
    foot = window("foot")
    begin("xterm")
    window("xterm")
    choose("menu windows", "foot", launcher)
    wait("the window of the list is used", lambda: windows("foot")[0]["active"])
    for right in (True, False):
        choose("menu", "Fill the" if right else "As large", launcher)
        wait("the menu changes the window", lambda: windows("foot")[0]["maximized"] == right)
    settings(kind + "menu A line of my own = use foot, on-top on")
    choose("menu desktop", "line of my own", launcher)
    wait("a line of the settings", lambda: windows("foot")[0]["on-top"])
    choose("menu end", "Stay", launcher)
    choose("menu", "Close", launcher)
    wait("the menu closes the window", lambda: foot["id"] not in [one["id"] for one in windows()])


def try_screens():
    name = get("screens")[0]["name"]
    subprocess.run(["wlr-randr", "--output", name, "--scale", "2"], check=True, timeout=10)
    wait("the scale is 2", lambda: get("screens")[0]["scale"] == 2)
    subprocess.run(["wlr-randr", "--output", name, "--scale", "1", "--custom-mode", "1920x1080"], check=True, timeout=10)
    wait("the size is another", lambda: get("screens")[0]["width"] == 1920)
    subprocess.run(["wlr-randr", "--output", name, "--custom-mode", "1280x720"], check=True, timeout=10)
    wait("the size is as before", lambda: get("screens")[0]["width"] == 1280)


def try_nobody():
    """swayidle, and the lines of Luminus."""
    idle = begin("swayidle", "timeout", "1", "touch ~/away", "resume", "touch ~/back")
    wait("nobody is there", lambda: there(f"{HOME}/away"))
    check(not there(f"{HOME}/back"), "somebody is there")
    write("-k", "Shift_L")
    wait("somebody is there again", lambda: there(f"{HOME}/back"))
    end(idle)
    settings("away 1 second = run touch ~/own\n")
    wait("the line with away", lambda: there(f"{HOME}/own"))


def try_lock():
    begin("foot")
    window("foot")
    do("lock")
    wait("the screen is locked", lambda: running("swaylock"))
    time.sleep(1)
    write("rm -f ~/none; touch ~/none", "-k", "Return")
    wait("the password is wrong", lambda: "authenticate failed" in read(f"{HOME}/luminus.log"))
    time.sleep(0.5)
    check(running("swaylock"), "a wrong password has unlocked it")
    check(not there(f"{HOME}/none"), "a program below has got the password")
    write("secret", "-k", "Return")
    wait("the right password unlocks it", lambda: not running("swaylock"))
    write("touch ~/unlocked", "-k", "Return")
    wait("the terminal gets the keys again", lambda: there(f"{HOME}/unlocked"))


def said(*words):
    return subprocess.run(words, capture_output=True, text=True, check=False, timeout=10).stdout.strip()


def running(name):
    return subprocess.run(["pgrep", "-x", name], stdout=subprocess.DEVNULL, check=False).returncode == 0


def try_picture():
    folder = f"{HOME}/Pictures"
    write("-k", "Print")
    kept = wait("a picture in the folder", lambda: there(folder) and
                [name for name in os.listdir(folder) if os.path.getsize(f"{folder}/{name}") > 100])
    check(kept[0].endswith(".png"), "it is a picture")
    # One that the settings do not name.
    do("run grim ~/secret.png 2> ~/secret.txt")
    wait("grim has given up", lambda: read(f"{HOME}/secret.txt"))
    check(not there(f"{HOME}/secret.png"), "a program that nobody has named has seen the screen")
    check(ask("do", "picture").returncode == 1, "a script keeps a picture")


def try_chinese():
    os.makedirs(f"{HOME}/.config/fcitx5", exist_ok=True)
    with open(f"{HOME}/.config/fcitx5/profile", "w", encoding="utf-8") as file:
        file.write("[Groups/0]\nName=Default\nDefault Layout=us\nDefaultIM=pinyin\n[Groups/0/Items/0]\nName=pinyin\n"
                   "Layout=\n[Groups/0/Items/1]\nName=keyboard-us\nLayout=\n[GroupOrder]\n0=Default\n")
    method = begin("fcitx5", "--disable=xim")
    begin("foot", "sh", "-c", "head -n 1 > ~/chinese.txt")
    one = window("foot")
    # Before it is there, the letters come as they are.
    wait("fcitx5 writes Chinese", lambda: said("fcitx5-remote", "-n") == "pinyin")
    time.sleep(1)
    before = seen(one)
    write("nihao")
    wait("the list of words", lambda: seen(one) != before)
    write("-k", "space")
    time.sleep(0.5)
    write("-k", "Return")
    wait("the words", lambda: read(f"{HOME}/chinese.txt").endswith("\n"))
    check(read(f"{HOME}/chinese.txt") == "你好\n", f"these are other words: {read(f'{HOME}/chinese.txt')!r}")
    end(method)
    check(method.returncode in (0, -15), "it has crashed")


def try_keyboard():
    """One on the screen, for fingers."""
    if not shutil.which("wlrctl"):
        raise LeftOut("there is no wlrctl to click with")
    before = Picture().dot(20, 700)
    keys = begin("wvkbd-mobintl", "-L", "250")
    wait("it is seen", lambda: Picture().dot(20, 700) != before)
    begin("foot", "sh", "-c", "head -n 1 > ~/fingers.txt")
    window("foot")
    time.sleep(1)
    # Somewhere in the row with letters, and then Enter from a real one.
    subprocess.run(["wlrctl", "pointer", "move", "-5000", "-5000"], check=True, timeout=10)
    subprocess.run(["wlrctl", "pointer", "move", "630", "550"], check=True, timeout=10)
    subprocess.run(["wlrctl", "pointer", "move", "10", "10"], check=True, timeout=10)
    subprocess.run(["wlrctl", "pointer", "click"], check=True, timeout=10)
    time.sleep(1)
    write("-k", "Return")
    wait("a letter from it", lambda: len(read(f"{HOME}/fingers.txt").strip()) == 1)
    end(keys)


def try_night():
    """The screen of this trial has no table of colors, so it can only be asked whether the program finds the way."""
    log = f"{HOME}/night.txt"
    with open(log, "wb") as file:
        night = subprocess.Popen(["wlsunset", "-l", "13.7", "-L", "100.5"], stdout=file, stderr=file)
        time.sleep(3)
        end(night)
    check("doesn't support" not in read(log) and "not support" not in read(log), read(log))


def title(begins):
    return next((one["title"] for one in windows("firefox") if one["title"].startswith(begins)), None)


def refused():
    return title("refused")


def sees(color):
    """The page sees this color. A film is never quite the same."""
    said = title("shared")
    colors = [int(word) for word in said.split()[2:5]] if said else []
    return len(colors) == 3 and all(abs(color - right) < 12 for color, right in zip(colors, color))


def try_sharing():
    if not there("/dev/dri/renderD128") and there("/etc/debian_version"):
        raise LeftOut("xdg-desktop-portal-wlr 0.7 of Debian 13 shares nothing without a graphics card")
    folder = f"{HOME}/share"
    os.makedirs(folder, exist_ok=True)
    with open(f"{folder}/user.js", "w", encoding="utf-8") as file:
        # Nobody clicks on the page, and the question of Firefox itself is not that of the desktop.
        file.write('user_pref("media.getdisplaymedia.enabled", true);\n'
                   'user_pref("media.navigator.permission.disabled", true);\n'
                   'user_pref("dom.disable_open_during_load", false);\n'
                   'user_pref("media.getusermedia.require_user_activation", false);\n'
                   'user_pref("media.getdisplaymedia.require_user_activation", false);\n')
    parts = [begin("swaybg", "-c", "#804020")]
    wait("the wallpaper", lambda: Picture().dot(640, 600) == (0x80, 0x40, 0x20))
    tries = [([["-k", "Escape"]], refused), ([["-k", "Return"]], lambda: sees((0x80, 0x40, 0x20)))]
    if there("/etc/arch-release"):
        tries.append(([["green"], ["-k", "Return"]], lambda: sees((0x20, 0x80, 0x40))))
    for keys, right in tries:
        if ["green"] in keys:
            # From 0.8 on the list has the windows too. That of Firefox lies on this one, and nobody else sees it.
            begin("foot", "--title", "Something green", "-o", "colors-dark.background=208040", "sleep", "300")
            window("foot")
        begin("firefox", "--no-remote", "--profile", folder, f"{HERE}/share.html")
        one = window("firefox", 60)
        do(f"use {one['id']}, maximize off, size 600x400, place 0 0")
        wait("the page is there", lambda: title("waiting"), 40)
        time.sleep(1)
        write("-k", "space")
        wait("the page asks", lambda: running("fuzzel"), 40)
        time.sleep(1)
        for words in keys:
            write(*words)
            time.sleep(0.5)
        wait(f"the page hears the answer after {keys}", right, 30)
        close_all()
        time.sleep(1)
    end(*parts)


def try_off():
    """The screens go off, and a key brings them back."""
    do("screens off")
    time.sleep(1)
    # The older grim hears that there is no picture now, and the newer one waits until there is one.
    waits = begin("grim", f"{HOME}/off.png")
    time.sleep(1)
    write("-k", "Shift_L")
    wait("a program that waits for a picture ends", lambda: waits.poll() is not None)
    begin("foot")
    wait("the screen draws again", lambda: windows("foot") and seen(windows("foot")[0]) > 2)


def main():
    trials = {name[4:]: trial for name, trial in globals().items() if name.startswith("try_")}
    failed = []
    # From now on there is a keyboard, as on every computer. Programs miss the first key of the very first one.
    settings("")
    write("-k", "Shift_L")
    for name in sys.argv[1:] or trials:
        start = time.monotonic()
        try:
            settings("")
            trials[name]()
            said = "OK"
        except LeftOut as why:
            said = f"LEFT OUT  {why}"
        except (Failed, subprocess.SubprocessError, OSError, StopIteration, IndexError) as wrong:
            failed.append(name)
            said = f"FAIL  {wrong}"
            if not isinstance(wrong, Failed):
                traceback.print_exc()
            subprocess.run(["grim", f"{HOME}/failed-{name}.png"], timeout=20, check=False)
        print(f"{name:<12} {time.monotonic() - start:5.1f} s  {said}", flush=True)
        try:
            close_all()
        except (Failed, subprocess.SubprocessError) as wrong:
            failed.append(name)
            print(f"{name:<12} afterwards: {wrong}", flush=True)
    return failed


if __name__ == "__main__":
    wrong_ones = main()
    with open(f"{HOME}/result", "w", encoding="utf-8") as result:
        result.write(" ".join(wrong_ones) or "right")
