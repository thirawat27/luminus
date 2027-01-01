# Screens and workspaces

```conf
key super+tab       = workspace next
key super+shift+tab = workspace take next
key super+o         = screen take next
```

## Workspaces

Each screen has its own workspaces, four at first, and shows one of them. The setting `workspaces` changes how many.
When you change the workspace on one screen, the others stay as they are. With `workspaces together = yes` they come
along: all screens show the same number, except for a [stage](#show-something-to-others).

- Super+1 to Super+9 go to a workspace. With Shift the window comes along.
- Super+Ctrl+Right and Super+Ctrl+Left go to the next one. After the last one comes the first one.
- Super+Ctrl+D makes another one, up to 32, and Super+Ctrl+F4 takes this one away. Its windows go to the one before it.

A workspace can have a name, which bars and `luminus get screens` show as well:

```conf
workspace 2 = Mail
key super+m = workspace to Mail
key super+shift+m = workspace take to Mail
window thunderbird = workspace 2
workspaces around = no    # the last one is the end, and not followed by the first one
```

A key for a workspace that is not there does nothing. A [rule](rules.md) makes those that are missing.

## Several screens

New screens stand to the right of the others. "Next" is the one to the right, and after the last one comes the first
one.

- Super+` goes to the next screen, with the pointer and the keyboard.
- Super+O takes the window to the next screen.
- Super+Shift+O swaps the windows of two screens.

If you pull a screen out, its windows go to another one. Plug it in again, and they go back, to the same workspace.

## Size, scale and place

At first a screen has its best size, and a scale that fits how large it is. A line for the screen changes that, as soon
as you save the file:

```conf
screen eDP-1    = scale 1.5, place 0 0
screen HDMI-A-1 = size 2560x1440, rate 144, place 1280 0
screen DP-2     = turn left, adaptive on
screen DP-3     = off
```

| Behind the `=` | What it does |
|---|---|
| `size 2560x1440` | How many dots it shows |
| `rate 144` | How many pictures it shows in a second. Luminus takes the nearest that the screen has for this size. With a `size` and no `rate` it takes the fastest |
| `scale 1.5` | How large everything is, from 0.5 to 8 |
| `turn left` | For a screen that stands on its side: `left`, `right`, `over` or `none` |
| `place 1280 0` | Where its upper left corner is, in points, among all screens |
| `adaptive on` | The screen waits for the pictures of a game, if it can |
| `adaptive fullscreen` | The same, but only while a window fills it. Some screens flicker otherwise |
| `margin 20` | So much room at each edge stays free of windows, in points. `margin 0 0 40 0` is for above, right, below and left. Bars and a window that is fullscreen still go there |
| `hdr on` | It shows [HDR](#hdr-and-colors), if it can |
| `profile ~/screen.icc` | The [profile of its colors](#hdr-and-colors), with the whole path. `profile none` is without one |
| `animation workspace fade` | What is seen there [moves](settings.md#for-one-window-workspace-or-screen) in another way than elsewhere. `animation off` is without any motion |
| `off`, `on` | Whether it is used |

- `luminus get screens` has the names in `name`. Instead of the socket you can also write the maker, the model and the
  serial number, with a `*` for what you leave out: `screen *U2720Q* = scale 1.5` is for this model on any socket.
- A `*` alone is for all screens: `screen * = scale 2`.
- What a line does not name stays as it is from the beginning. If several lines fit, all count, from the first to the
  last.
- A place counts after the scale: a screen with 1920 dots and the scale 1.5 is 1280 points wide, so the next one stands
  at `1280 0`.
- The last screen that is on cannot be turned off.

A program that speaks `wlr-output-management`, such as `wlr-randr` or `kanshi`, can change all of this as well. What it
changed stays until you change the line for that screen.

## See it larger

`zoom in` and `zoom out` make a screen larger around the pointer, step by step, and `zoom` goes there and back. No key
has them at first:

```conf
key super+equal = zoom in
key super+minus = zoom out
zoom step       = 150
zoom lens       = 600
```

With `zoom lens` only a part around the pointer is larger, as below a glass that you move over a page, and all beside it
stays as it is. The number says how wide it is. `zoom smooth = no` shows the dots as they are. Pictures of the screen
and those that you share have the larger one too.

## Games

A game that fills the screen can show a picture as soon as it is ready, in the middle of the one before. That is a
little sooner, and the picture can be torn in two. It has to ask for it, and you have to let it:

```conf
tearing = fullscreen
screen DP-1 = adaptive fullscreen
```

`luminus get screens` says in `tearing` and `adaptive` what the screen really does. `luminus get frames` says
[how long a picture takes](scripts.md#get), and what is in the way when a game does not go to the screen directly.

## HDR and colors

```conf
screen DP-1  = hdr on
screen eDP-1 = profile ~/.config/luminus/laptop.icc
```

- With `hdr on` the screen shows more colors, and parts of a picture that are much brighter than white. Programs hear of
  it and can send such pictures, for example `mpv`. All other windows look as before, and blur, shadows and round
  corners stay.
- A program that sends HDR to a screen without it is still shown with the right colors. Only what is brighter than white
  looks white there.
- With `profile` the colors are right on a screen that was measured. It is an ICC file, as a tool such as DisplayCAL
  makes it. A screen with HDR does not use its profile. The pointer is not changed while the card draws it.

`luminus get screens` says in `hdr` and `profile` what the screen really does. If `hdr` stays `false`, the log says why:
the screen, its cable or the driver of the card cannot do it, or the card cannot calculate with such colors.
`luminus-plain` has none of this.

> [!NOTE]
> The tests look at the colors of a picture with HDR and with a profile, also in
> [a virtual machine](problems.md#what-nobody-has-tried-yet), but nobody has tried it on a real screen with HDR yet.
> Pictures that you take of a screen with HDR or a profile have the colors that go to the screen, so they look
> pale or wrong elsewhere. Pictures of a single window are right. While either is on, the card draws every picture of
> the screen once more, which takes a little longer.

## Show something to others

```conf
key super+p       = stage
key super+shift+p = stage hold
```

With two screens, press Super+P on the one that others look at, such as a projector. It becomes a **stage**: bars leave
it, and only windows are on it. With Super+Shift+P its picture stands still, while you prepare the next window there.
Press it again, and the others see what is there now.

> [!NOTE]
> All of this was tried with screens that exist only in a test, and not with real ones.
