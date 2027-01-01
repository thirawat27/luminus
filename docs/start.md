# Getting started

```sh
luminus
```

Type this in a console, and Luminus starts. If you are in another Wayland desktop, it starts in a window there, which is
a good way to try it. `luminus --title Try` gives that window a name, and `luminus --socket try` tells programs where
to find it: `WAYLAND_DISPLAY=try foot`. After [the installation](install.md) it is also a session at the login screen.

You see a dark screen and a pointer. That is all of it: Luminus brings no bar, no wallpaper and no launcher. You choose
them yourself, [below](#make-it-yours).

## The first keys

Super is the key with the Windows sign.

| Key | What happens |
|---|---|
| Super+Enter | A terminal opens |
| Super | A list of all programs, if a launcher is installed |
| Alt+Tab | Another window. Hold Alt and press Tab again for the next one |
| Alt+F4 | The window closes |
| Super+Left, Super+Right | The window takes half of the screen |
| Super+Up | It fills the screen. On a half it goes to the upper quarter |
| Super+Down | Back again, and then away |
| Super+D | All windows go away, or come back |
| Super+1 to Super+9 | Another workspace. There are four at first |
| Super+Shift+1 to Super+Shift+9 | The window comes along to that workspace |
| Super+T | The windows arrange themselves in the next way |

[All keys](keys.md#the-usual-keys) are on their own page.

## The mouse and the finger

- Hold the title to move a window, and its edge to change its size.
- Hold **Super** and drag anywhere on the window to move it. With the right button you change its size.
- Drag a window to the left or right edge of the screen for a half, to a corner for a quarter, and to the upper edge for
  all of it.
- Click twice on the title to fill the screen.
- Rest a window on the title of another one for a moment, and let go: now they are tabs.
- Three fingers on a touchpad that go to the left or right change the workspace.
- A finger does the same as a mouse. Where a program knows nothing of fingers, one that rests is the right button.
- The pen of a drawing tablet is a mouse as well: its tip is the left button, and its buttons are the right and the
  middle one. A program for drawing that knows of tablets gets it with its pressure and all.
- A game may hold the pointer as long as you use its window. Go to another window with Alt+Tab to get out.

More of these, and the corners of the screen, are in [Keys and actions](keys.md#mice-touchpads-corners-and-edges).

A window without a title draws its own, as those of GNOME do.

## Your settings

The first time, Luminus writes `~/.config/luminus/luminus.conf` with every setting and every key in it. Each line begins
with a `#`, which means that it does not count. Take the `#` away, change what is behind the `=`, and save:

```conf
gap = 12
key super+b = run firefox
```

There is nothing to start again. If you made a mistake, ask what is wrong:

```sh
luminus check
```

```text
/home/you/.config/luminus/luminus.conf
Line 1: There is no setting "gapp". Perhaps it is "gap"
```

[Settings](settings.md) has all of them. To begin with more, copy one of the [examples](../examples/windows.conf).

## Make it yours

Programs that begin together with Luminus stand behind `start`, one in each line. These are such as many people use.
None of them is a part of Luminus, so install them first:

```conf
start = waybar
start = swaybg -i ~/Pictures/wallpaper.jpg
start = mako
```

In Debian and Ubuntu `waybar` and `mako` begin by themselves with a session. Leave their lines out there, or you see the
bar twice. `systemctl --user status waybar` says whether it is so on your computer.

Programs that only know X11 come through Xwayland. It starts with the first of them, and ends some time after the last
one. With `x11 = always` it stays, so that the first one comes sooner. `start x11` has what these programs need each
time:

```conf
start x11 = xrdb ~/.Xresources
```

After a login, D-Bus and systemd hear of Luminus as well. What they start comes to its screens, and services that belong
to `graphical-session.target` begin and end with it. Do not start such a service here a second time. The setting
`session` changes this, for example for a Luminus without a screen of its own that you look at from somewhere else.

[Screenshots and sharing](share.md) tells of pictures of the screen, input methods, a keyboard on the screen and light
for the night.

Luminus speaks the protocols that bars, wallpapers and messages need: `wlr-layer-shell`, `ext-workspace`,
`wlr-foreign-toplevel-management` and `wlr-output-management`.

## Lock the screen

**Super+L** locks it, if one of `swaylock`, `hyprlock`, `gtklock` or `waylock` is installed. While the screen is locked
nothing else is seen and no key does anything else, also if that program crashes.

## When nobody is there

```conf
away 5 minutes  = lock
away 10 minutes = screens off
```

Each line counts from the last time that you did something. Every action can stand there, also several with commas. The
next key or the mouse switches the screens on again. As long as a film is seen, nobody counts as away.

If you want to do it with `swayidle`, that works too.

## Leave

Press **Super+X** and choose "End Luminus". It asks once more, for this ends all programs too, so save your work first.
From a terminal it goes at once:

```sh
luminus do end
```

If you want a key for it:

```conf
key ctrl+alt+delete = end
```

What has to happen before stands behind `end`, one command in each line:

```conf
end = playerctl pause
end = rsync -a ~/Documents /mnt/copy
```

Programs are still there while these run. Luminus waits for all of them, but not for more than 3 seconds. If you ask
again, it does not wait at all.

Ctrl+Alt+F1 to Ctrl+Alt+F12 always lead to another console, whatever your settings are.

Next: [Keys and actions](keys.md), or [what to do when something does not work](problems.md).
