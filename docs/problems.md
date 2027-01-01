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

## Names and menus are boxes in the place of letters

There is no font for this language, or none at all. Install one, such as `fonts-noto` on Debian and Ubuntu,
`google-noto-sans-fonts` on Fedora, or `noto-fonts` on Arch, and start Luminus again.

## A key does nothing

- It may start a program that is not installed. Super alone needs a launcher, and the keys for sound and light need
  other programs: see [the end of the list](keys.md#all-actions).
- Try the action by itself: `luminus do terminal`.
- A menu or a program that keeps the whole keyboard gets all keys first.
- With `menus = launcher` menus need a program such as `fuzzel`, as the launcher does. `menus = own` needs none.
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

`compositor doesn't support wlr-screencopy-unstable-v1`, `no virtual keyboard`, and the like: only programs that you
name may do that. Start it with `run trusted`, or write `trust = all`: see [who may see the
screen](share.md#who-may-see-the-screen).

## Nothing happens when I share the screen

- Choose a screen in the list. If there is no list, install `fuzzel`.
- Install `xdg-desktop-portal-wlr` and `pipewire`, and start Luminus again.
- The browser has to run as a program for Wayland.

## What does not work yet

These things only work in part:

- Sharing one window, and not the whole screen, does not work on Debian 13. See
  [Share a screen](share.md#share-a-screen).
- With a pen you cannot drag something out of a program that knows of drawing tablets. Use a mouse for that.
- The buttons on a drawing tablet itself only do something in programs that know of them. The settings cannot give them
  an action.
- Programs for X11 cannot ask for all keys. Give them with `all-keys`.

## What nobody has tried yet

With [the image for a USB stick](hardware.md) you can try these on your computer without installing anything. It has a
list of what to look at.

The tests use a screen, a mouse, fingers and a drawing tablet that exist only in the test. The session from the login
screen, two screens and `swaylock` were tried in a virtual machine, whose card only exists there. On a real computer it
was started from the USB stick, on one so far, and it works there. Nobody has told yet about other graphics cards and
screens, what programs do together with the card (explicit sync, glasses for games, pictures that are torn, a screen
that adapts, HDR and profiles of screens, going on after it was reset), touchpads, touchscreens and drawing tablets, and
the settings for mice and touchpads. Nobody has tried a real game, a real program for drawing or a program that shows a
virtual machine either: programs that hold the pointer, draw with a pen or want all keys are only those of the tests.

Tried with the real programs, but on a screen that nobody sees: Firefox, `foot`, programs with GTK and Qt, `swaylock`,
`swayidle`, `waybar`, `fuzzel`, `fcitx5` and [some more](tests.md#with-real-programs). Whether the light really gets
warmer at night needs a real screen: `wlsunset` was only seen to start.

[HDR, profiles and the light for the night](screens.md#hdr-and-colors) were also tried in a virtual machine. Its card
cannot do HDR, so its driver was changed for this test only, to say that it can. The kernel then got pictures with 10
bits and was told of HDR, and the colors that went to the screen were right. What the eye sees needs a real screen.

If you try one of these, tell how it went, also when all is well.

## Tell of a problem

Say what you did, what happened, and what you expected. Add the part of the log from around that time, and what `luminus
check` says. The log can have the names of your screens and folders in it, so look at it first. A problem with security
[goes another way](../SECURITY.md).
