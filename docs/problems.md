# Problems, and what to do

```sh
luminus check                                  # is something wrong with the settings?
luminus > ~/luminus.log 2>&1                   # start it with a log
```

Luminus writes everything that goes wrong to its log. Where that is after a login depends on your login screen, so start
Luminus from a console as above to be sure.

## My settings do not count

Ask `luminus check`. It reads the same file, and says which line is wrong. If it says "Everything is right":

- Does the line still begin with a `#`? Then it is a remark.
- Is the same setting there again further below? The last one counts.
- `start` only counts when Luminus begins, and `environment` for programs that start afterwards.

## A key does nothing

- It may start a program that is not installed. Super alone needs a launcher, and the keys for sound and light need
  other programs: see [the end of the list](keys.md#all-actions).
- Try the action by itself: `luminus do terminal`.
- A menu or a program that keeps the whole keyboard gets all keys first.
- Alt+Space asks for a menu that only a desktop shows.
- A program with another computer in it, such as a virtual machine, may have all keys while you use its window.
  **Super+Escape** takes them back. `programs take keys = no` keeps them from all programs.

## The pointer does not come out of a window

A game may hold the pointer. It has it only as long as you use its window, so a key gets you out: Alt+Tab goes to
another window, and where there is no other one, Super opens your launcher. If the game has all keys as well, press
Super+Escape first.

## A window is gone

Hold Alt and press Tab: windows that were put away are there as well. If you have put it aside, Super+S calls it.
Perhaps it is on another workspace. This lists all of them:

```sh
luminus get windows
```

`luminus do use firefox` brings it back from wherever it is.

## It does not start

- `Cannot use the screens and keyboards of this computer`: start it from a console, not through SSH, and with `seatd` or
  `systemd-logind` running.
- `Cannot draw on this computer`: there is no 3D. Luminus then goes on with `luminus-plain` by itself, which has no blur
  and no shadows. You can also start `luminus-plain` yourself.

## Scripts say "There is no Luminus to ask here"

The program does not run in Luminus, or a desktop has started Luminus and keeps this to itself. From SSH, say where it
is:

```sh
export LUMINUS_SOCKET=$(ls "$XDG_RUNTIME_DIR"/luminus-*.sock | head -n 1)
luminus get windows
```

## The screen is stuck

Ctrl+Alt+F2 leads to another console, whatever Luminus does with its other keys. Log in there. `pkill luminus` ends it,
and with it all of its programs.

## The screen is black after it was locked

The program that locked it has probably crashed. Then everything stays locked, so that nobody gets in that way. Go to
another console with Ctrl+Alt+F2, log in there, and start such a program again in Luminus:

```sh
export LUMINUS_SOCKET=$(ls "$XDG_RUNTIME_DIR"/luminus-*.sock | head -n 1)
luminus do run swaylock
```

Then go back to the console of Luminus.

## A program cannot see the screen or type

`compositor doesn't support wlr-screencopy-unstable-v1`, `no virtual keyboard`, and the like: only programs that you name
may do that. Start it with `run trusted`, or write `trust = all`: see
[who may see the screen](share.md#who-may-see-the-screen).

## Nothing happens when I share the screen

- Choose a screen in the list. If there is no list, install `fuzzel`.
- Install `xdg-desktop-portal-wlr` and `pipewire`, and start Luminus again.
- The browser has to run as a program for Wayland.

## What does not work yet

| What | Why |
|---|---|
| Sharing one window and not the whole screen | `xdg-desktop-portal-wlr` can do that from 0.8 on, and nobody has tried it here |

Some things only work in part:

- With a pen you cannot drag something out of a program that knows of drawing tablets. Use a mouse for that.
- The buttons on a drawing tablet itself only do something in programs that know of them. The settings cannot give them
  an action.
- Programs for X11 cannot ask for all keys. Give them with `all-keys`.

## What nobody has tried yet

The tests use a screen, a mouse, fingers and a drawing tablet that exist only in the test. Not tried yet are real
graphics cards, real screens, touchpads, touchscreens and drawing tablets, the settings for mice and touchpads, and the
session at the login screen. Lock screens and what happens when nobody is there were tried with programs of the tests,
and not with `swaylock` and `swayidle`. The same goes for programs that hold the pointer, draw with a pen or want all
keys: nobody has tried a real game, a real program for drawing or a real virtual machine. If you try one of them, tell
how it went, also when all is well.

## Tell of a problem

Say what you did, what happened, and what you expected. Add the part of the log from around that time, and what `luminus
check` says. The log can have the names of your screens and folders in it, so look at it first. A problem with security
[goes another way](../SECURITY.md).
