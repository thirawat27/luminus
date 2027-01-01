# Luminus

A Wayland window manager that is easy to set up: one line for each thing, changes at once, tabs, windows that arrange
themselves, blur and round corners.

```conf
# ~/.config/luminus/luminus.conf
key super+return = terminal
key super+q      = close
window firefox   = workspace 2, maximize
gap              = 8
```

Save the file, and it counts. If a line is wrong, Luminus says which one and what you may have meant, and all other
lines still work.

> [!NOTE]
> It works on a real computer from the USB stick, but so far only one has been tried. Yours may have another graphics
> card, so [try it from a USB stick](docs/hardware.md) first, without installing anything, and say how it went.

## Install

On Debian 13, Ubuntu 26.04, Fedora 45 and Arch, with a processor of the kind x86_64, this is all of it:

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh
```

It takes the right package, checks its SHA256 sum, and installs it together with a terminal and a launcher. Then choose
"Luminus" at the login screen, or type `luminus` in a console. The same line brings Luminus up to date later. This one
takes it away again, and leaves your settings:

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh -s -- --remove
```

To look at the script before it does anything:

```sh
curl -fsSLO https://github.com/thirawat27/luminus/releases/latest/download/install.sh
less install.sh
sh install.sh
```

[Installing](docs/install.md) has the way by hand, without `curl`, a version that is only there to try, and back to
an older one.

## The first five minutes

1. Press **Super+Enter** for a terminal. It opens the first one that you have, such as `foot` or `kitty`.
2. Tap **Super** alone for a list of all programs. That is the launcher. `fuzzel` comes along with the installation.
3. Press **Super+Left** and **Super+Right** to put windows side by side, and **Super+Up** to fill the screen.
4. Press **Super+T**. Now the windows arrange themselves. Press it again for the next way.
5. Open `~/.config/luminus/luminus.conf`. Luminus has written it for you, with every setting and every key in it. Take
   the `#` away from a line, change it, and save.

To leave, press **Super+X** and choose "End Luminus". It asks once more, so that nobody loses their work.
[Getting started](docs/start.md) goes on from here.

## Ask it for things

What a key can do, a script can do as well, with the same names:

```sh
luminus do workspace 2, maximize   # does it now
luminus get windows                # tells what there is, as JSON
luminus watch                      # a line of JSON whenever something changes
```

## What is in it

- One file of settings, with a line for each thing. It counts when it is saved, and a wrong line stops nothing else.
- Four ways in which windows arrange themselves, for each workspace, and halves and quarters for those that do not.
- Parts of the screen with your own names, where a key or the mouse puts windows.
- Tabs of windows of any program, windows that are put aside, and windows of which only the title is seen.
- The same 139 actions for keys, buttons of a mouse, swipes, pinches, corners, touchscreens, rules and scripts.
- Workspaces for each screen, and a screen for others to look at, whose picture can be held.
- Blur, shadows, round corners and a magnifier. Without a graphics card it goes on without blur and shadows.
- Pictures of the screen and sharing it, only for programs that you name.
- [HDR and profiles](docs/screens.md#hdr-and-colors) for the colors of a screen, together with blur and shadows.
- Input methods for Chinese, Japanese and more, keyboards on the screen, and light for the night.
- Locking and switching the screens off when nobody is there, and programs for X11.
- [Help for hands](docs/settings.md#help-for-hands) that find a keyboard or a mouse hard: sticky, slow and bounce keys,
  a pointer that the numbers of the keyboard move, clicks by resting, and a lens.
- Settings for all mice and touchpads, or for a single one.
- [Menus](docs/keys.md#menus) for windows, for programs and to leave, with lines of your own.

Titles show the name of the window and the buttons that you want. [Another program](docs/titles.md) can draw them too.

## Documents

**To use it**

- [Installing](docs/install.md), bringing it up to date, and removing it
- [Try it from a USB stick](docs/hardware.md) without installing anything, and what to look at on real hardware
- [Getting started](docs/start.md)
- [Settings](docs/settings.md): each one
- [Keys and actions](docs/keys.md): each one
- [Rules for windows](docs/rules.md)
- [Screenshots, sharing, and who may see the screen](docs/share.md)
- [Screens and workspaces](docs/screens.md)
- [Scripts](docs/scripts.md)
- [Problems, and what to do](docs/problems.md)

After the installation `man luminus` and `man luminus.conf` have the short form.

**To make a desktop with it**

- [The protocol luminus-shell](docs/protocol.md)
- [Draw the titles yourself](docs/titles.md)

**To change it**

- [Building](docs/building.md)
- [The code](docs/code.md)
- [Tests](docs/tests.md)
- [Taking part](CONTRIBUTING.md), [what has changed](CHANGELOG.md), and [how to tell of a security problem](SECURITY.md)

## Examples

- [windows.conf](examples/windows.conf) for people who come from Windows
- [animations.conf](examples/animations.conf) with windows and workspaces that move
- [tiling.conf](examples/tiling.conf) with windows that arrange themselves, and only keys
- [touchscreen.conf](examples/touchscreen.conf) for a laptop with a touchscreen
- [status.py](examples/status.py), a script that follows what happens
- [desktop.py](examples/desktop.py) and [titles.c](examples/titles.c), the beginning of a desktop of your own

## License

[Apache License 2.0](LICENSE). Copyright 2026 Thirawat Sinlapasomsak.

Luminus stands on [wlroots](https://gitlab.freedesktop.org/wlroots/wlroots) and
[SceneFX](https://github.com/wlrfx/scenefx), which both have the MIT license. The patches for them keep their license,
and so does each protocol in `protocol/` that comes from somewhere else.
