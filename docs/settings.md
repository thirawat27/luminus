# Settings

```conf
gap         = 12
corners     = 8
title color = #1f3b4d
focus       = pointer
```

The file is `~/.config/luminus/luminus.conf`, or `$XDG_CONFIG_HOME/luminus/luminus.conf`. If there is none, Luminus
writes one with everything in it, and `luminus example` shows the same at any time.

## How the file works

- One line is one thing: a name, a `=`, and what it is.
- It counts as soon as you save it.
- A line that is wrong is left out, and all others still work. `luminus check` says what is wrong, and a notice on the
  screen tells the first one, if `notify-send` and something such as `mako` is there.
- A remark begins with `#` and a space, also behind a setting. `#1e90ff` without a space is a color.
- Capital letters make no difference in names. Spaces around the `=` do not matter.
- If the same setting or key is there twice, the last one counts.
- Yes and no can also be `on` and `off`, or `true` and `false`.
- Sizes are in points. On a screen with the scale 2 a point has two dots.
- `luminus do reload` reads it again, and so does the signal `SIGHUP`.
- The file may be a link to one in another folder.

## The lines

| Line | What it does |
|---|---|
| `gap = 8` | A setting: all of them are [below](#all-settings) |
| `key super+b = run firefox` | [A key](keys.md) and what it does |
| `mouse super+middle = close` | [A button or the wheel](keys.md#mice-touchpads-corners-and-edges) of a mouse, with keys beside it, or on a title, a border or the desktop |
| `region wide = 0% 0% 67% 100%` | [A part of the screen](keys.md#your-own-parts-of-the-screen) with a name, that windows can fill |
| `swipe 3 up = windows next` | Three or four fingers on a touchpad that go `left`, `right`, `up` or `down` |
| `pinch 4 in = show-desktop` | Three or four that go closer together, or with `out` apart |
| `corner top-left = show-desktop` | The pointer that rests in a corner of the screen |
| `touch left = workspace previous` | A finger that comes from an edge of a touchscreen |
| `window firefox = workspace 2` | [What happens to the windows](rules.md) of a program |
| `device Logitech* = speed -20` | [One mouse, touchpad, touchscreen or tablet](#one-device) alone |
| `screen HDMI-A-1 = scale 1.5` | [Size, scale and place](screens.md#size-scale-and-place) of a screen |
| `workspace 2 = Mail` | [A name for a workspace](screens.md#workspaces). It stands for that number on every screen |
| `start = waybar` | A program that begins together with Luminus. It does not begin again when you save the file |
| `start trusted = fcitx5` | The same for one that [may see the screen and type](share.md#who-may-see-the-screen) |
| `start x11 = xrdb ~/.Xresources` | A command that runs each time when Xwayland has started, for programs that only know X11 |
| `end = playerctl pause` | A command that is done [before Luminus ends](start.md#leave) |
| `away 5 minutes = lock` | [What happens when nobody is there](start.md#when-nobody-is-there) |
| `menu My files = run thunar` | [A line in the menu](keys.md#menus) of Super+X |
| `start = none`, `end = none` | Forgets all such lines above this one |
| `include = other.conf` | [Another file](#several-files) with such lines, in the place of this one |
| `environment MOZ_ENABLE_WAYLAND = 1` | A variable for all programs that start from then on |

## Several files

```conf
include = keys.conf
include = ~/shared/rules.conf
```

- A name alone lies beside the file that names it. Files can name others, up to 8 inside of each other.
- All of them are watched, and `luminus check` says in which one something is wrong.
- Whoever looks after a computer can write `/etc/xdg/luminus/luminus.conf` for everybody. It is read before your own
  file, so your lines count more: a setting or a key that is in both is yours, `none` takes a key away, and `start =
  none` forgets the programs that it starts. With `--config` it is not read. `$XDG_CONFIG_DIRS` names other folders for
  it.

## All settings

This table is written by the program itself.

<!-- settings: written by tests/documents.sh -->
| Setting | It takes | Without it | What it is |
|---|---|---|---|
| `workspaces` | 1 to 32 | `4` | How many workspaces each screen has from the beginning |
| `workspaces around` | yes or no | `yes` | Whether the first workspace comes after the last one |
| `workspaces together` | yes or no | `no` | Whether all screens show the same workspace, except for a stage |
| `gap` | 0 to 200 | `8` | The room around windows that share a screen, in points |
| `corners` | 0 to 40 | `12` | How round the corners of windows are |
| `edge pull` | 0 to 100 | `8` | How strongly the edges of the screen and of other windows hold a window that the mouse moves or resizes, in points. 0 is not at all |
| `edge snap` | 0 to 200 | `4` | How near to an edge of the screen the pointer has to come for a window to fill a half, a quarter or all of it. 0 is never |
| `region key` | none, shift, ctrl, alt or super | `shift` | The key that is held while the mouse moves a window to drop it into a region |
| `pull off` | 0 to 1000 | `16` | How far a window that fills something has to be pulled until it comes off |
| `border grip` | 0 to 50 | `8` | How far outside of a window with a title its border can still be held to resize it |
| `border corner` | 0 to 200 | `20` | How far from a corner of a window both of its edges are held at once |
| `double click` | 50 to 2000 | `400` | How many milliseconds may lie between both clicks on a title |
| `zoom step` | 105 to 400 | `125` | How much larger all is after each "zoom in", in percent |
| `zoom lens` | 0 to 4000 | `0` | How wide a lens around the pointer is, in points, and all beside it stays as it is. 0 makes the whole screen larger |
| `zoom smooth` | yes or no | `yes` | Whether what is larger gets soft edges, and not dots with sharp ones |
| `blur` | auto, yes or no | `auto` | Whether what is behind a bar or a menu of glass is blurred. With auto it stops while the graphics card is too slow for it |
| `shadows` | yes or no | `yes` | Whether windows have shadows |
| `shadow size` | 0 to 100 | `28` | How far the shadow of the window that is used reaches. That of the others is smaller |
| `shadow color` | a color | `#1e1c3c` | The color of the shadows |
| `titles` | yes or no | `yes` | Whether windows that do not draw a title themselves get one, with buttons to hide, fill and close |
| `title height` | 20 to 80 | `36` | How high they are |
| `title color` | a color | `#42434e` | What they are made of |
| `title color unused` | a color | empty | The same for windows that are not used now. Empty is as above |
| `title buttons` | a color | `#f7f7fa` | The color of the buttons, the names and the tabs on them |
| `title buttons unused` | a color | empty | The same for windows that are not used now. Empty is as above, but a little weaker |
| `title left` | a list of hide, fill, close, menu, roll, everywhere and on-top | empty | Which buttons are at the left end of a title |
| `title right` | a list of hide, fill, close, menu, roll, everywhere and on-top | `hide, fill, close` | Which ones are at the right end |
| `title text` | no, left or middle | `middle` | Where the name of the window is on its title, or no for none |
| `title filled` | yes or no | `yes` | Whether windows that fill the screen keep their title. Those with tabs always do |
| `line color` | a color | `#565866` | The color of the thin line around windows with a title |
| `line color unused` | a color | empty | The same for windows that are not used now. Empty is as above |
| `line width` | 0 to 20 | `1` | How wide that line is |
| `hint color` | a color | `#8576ea` | The color of the area that shows where a window goes when the mouse lets go of it. One sees through it |
| `focus` | click or pointer | `click` | Which window has the keyboard: the one that was clicked, or the one below the pointer |
| `focus raise` | 0 to 10000 | `0` | With "focus = pointer", after so many milliseconds that window comes to the front. 0 is never |
| `tearing` | no or fullscreen | `no` | Whether a game that fills the screen may show a picture at once, in the middle of the one before. It comes a little sooner then, and can be torn in two |
| `x11` | needed, always or no | `needed` | Whether Xwayland runs, for programs that only know X11: as long as there is one, always, or never. It counts when Luminus starts |
| `animations` | yes or no | `yes` | Whether anything moves by itself: windows that go to their new place, and workspaces when the fingers let go |
| `choice outline` | yes or no | `yes` | Whether Alt+Tab brings the chosen window to the front, with a line around it, when no desktop shows a list |
| `choice list` | yes or no | `yes` | Whether Alt+Tab shows a list with the names of the windows, when no desktop does |
| `menus` | own or launcher | `own` | Who shows menus when no desktop does: Luminus itself, or the program that shows the list of all programs |
| `font` | text | `Sans 10` | The letters of titles and menus: a name, perhaps a word such as Bold, and a size in points from 4 to 40 |
| `trust` | chosen or all | `chosen` | Which programs may see the screen, type for you and hear every key: those behind "start trusted" and "run trusted", or all that are not in a sandbox |
| `sharing` | yes or no | `yes` | Whether a program such as a browser can ask to show a screen to others. You choose which one each time. It counts when Luminus starts |
| `session` | console, yes or no | `console` | Whether D-Bus and systemd hear of Luminus, so that what they start comes to its screens: when it was started from a console or a login screen and not in a window, always, or never. It counts when Luminus starts |
| `remember` | yes or no | `no` | Whether a program opens its window again where it was the last time, and as large |
| `notices` | yes or no | `yes` | Whether a line that is wrong is told on the screen when this file is read. This needs notify-send, and a program that shows notices, and works where D-Bus hears of Luminus |
| `usual keys` | yes or no | `yes` | Whether the keys, buttons and swipes at the end of this file are there without being written down |
| `keyboard layout` | text | empty | One or more layouts, such as "us, th". Super+Space goes to the next one. Empty is that of the system |
| `keyboard variant` | text | empty | A variant for each of the layouts, such as "dvorak," |
| `keyboard options` | text | empty | Options of XKB, such as "caps:escape, grp:alt_shift_toggle" |
| `keyboard remember` | no or window | `no` | Whether each window keeps the layout that you have used in it last. A new one begins with the first layout |
| `keyboard repeat` | 0 to 200 | `25` | How often a key that is held comes again in a second. 0 is never |
| `keyboard delay` | 50 to 5000 | `600` | After how many milliseconds that begins |
| `keyboard numbers` | yes or no | `no` | Whether the keys on the right of a keyboard write numbers from the beginning |
| `keys by place` | yes or no | `no` | Whether super+q and all others are the keys at that place of an English keyboard, whatever is written on them |
| `programs take keys` | yes or no | `yes` | Whether a program with another computer in it may have all keys while it is used. Super+Escape takes them back |
| `middle paste` | yes or no | `yes` | Whether the middle button pastes what was marked last. Programs for X11 still do it among themselves |
| `mouse speed` | -100 to 100 | `0` | From -100 to 100 |
| `mouse even` | yes or no | `no` | Whether the pointer goes the same way however fast the hand is, which some like for games |
| `mouse curve` | a step and 2 to 64 speeds, such as 1 0 1 3 6 | empty | How fast the pointer goes for each speed of the hand, in place of both lines above. Empty is without one |
| `mouse angle` | 0 to 359 | `0` | How many degrees the mouse lies turned to the right in your hand, so that up is up again |
| `mouse natural` | yes or no | `no` | Whether the wheel moves the page and not the view |
| `mouse left-handed` | yes or no | `no` | Whether the buttons are the other way around |
| `mouse scroll` | 10 to 1000 | `100` | How far the wheel scrolls, in percent |
| `mouse scroll curve` | a step and 2 to 64 speeds, such as 1 0 1 3 6 | empty | The same as "mouse curve" for a mouse that scrolls with a button |
| `mouse scroll way` | usual, fingers, edge, button or never | `usual` | With what a mouse without a wheel scrolls: "button" is one that you hold while you move it |
| `mouse scroll button` | usual, middle, right, back or forward | `usual` | Which button that is |
| `mouse scroll lock` | yes or no | `no` | Whether you press that button once, and once more at the end, and do not have to hold it |
| `sticky keys` | no, shift or yes | `no` | Whether Shift, Ctrl, Alt and Super count for the next key when you tap them. "shift": after five taps of it |
| `slow keys` | 0 to 5000 | `0` | How many milliseconds a key has to be held until it counts |
| `bounce keys` | 0 to 5000 | `0` | For how many milliseconds the same key does not count again |
| `rest click` | 0 to 10000 | `0` | After how many milliseconds the pointer clicks when it has moved and rests. 0 is never |
| `mouse keys` | yes or no | `no` | Whether the numbers at the right side of the keyboard move the pointer and click |
| `mouse keys speed` | 10 to 5000 | `600` | How many points in a second that is, once a key is held for a second |
| `mouse middle` | yes or no | `no` | Whether both buttons at once are the middle one |
| `touchpad speed` | -100 to 100 | `0` | From -100 to 100 |
| `touchpad even` | yes or no | `no` | Whether the pointer goes the same way however fast the finger is |
| `touchpad curve` | a step and 2 to 64 speeds, such as 1 0 1 3 6 | empty | How fast the pointer goes for each speed of the finger, in place of both lines above. Empty is without one |
| `touchpad natural` | yes or no | `yes` | Whether two fingers move the page and not the view |
| `touchpad left-handed` | yes or no | `no` | Whether the buttons are the other way around |
| `touchpad scroll` | 10 to 1000 | `100` | How far two fingers scroll, in percent |
| `touchpad scroll curve` | a step and 2 to 64 speeds, such as 1 0 1 3 6 | empty | The same for two fingers that scroll |
| `touchpad scroll way` | usual, fingers, edge, button or never | `usual` | With what it scrolls: two fingers, or one at the right edge |
| `touchpad click` | usual, areas or fingers | `usual` | Which button it is when you press it down: that of the area below your finger, or that of so many fingers |
| `touchpad tap` | yes or no | `yes` | Whether a tap is a click, one with two fingers the right button and one with three the middle one |
| `touchpad drag` | yes or no | `yes` | Whether a tap and a finger that stays afterwards drag |
| `touchpad tap order` | right-middle or middle-right | `right-middle` | What two fingers and three fingers are, with a tap and with a click |
| `touchpad drag lock` | no, short or yes | `no` | Whether you can lift the finger while you drag: for a moment, or until the next tap |
| `touchpad drag fingers` | no, three or four | `no` | Whether so many fingers drag. Swipes with as many are gone then |
| `touchpad rest` | never, always or mouse | `never` | When the touchpad does nothing at all: always, or while there is a mouse |
| `touchpad typing` | yes or no | `yes` | Whether the touchpad rests while somebody types |
| `cursor theme` | text | empty | The name of the pictures of the pointer. Empty is that of the system |
| `cursor size` | 8 to 256 | `24` | How large they are |
| `cursor hide` | 0 to 3600 | `0` | After how many seconds the pointer is hidden when nobody moves it. 0 is never |
| `cursor hide typing` | yes or no | `no` | Whether it is hidden while somebody types, until it moves |
| `corner delay` | 0 to 5000 | `300` | How many milliseconds the pointer has to rest in a corner of the screen before that does something |
<!-- end -->

## Windows and titles

```conf
gap           = 4
corners       = 0
shadows       = no
title height  = 28
title color   = #202020
title buttons = #ffffff
line color    = #3a3a3a
```

Luminus draws a title for each window that does not draw one itself, with the name of
the window and three buttons: hide, fill and close. A desktop can [draw them in another way](titles.md), and then these
colors and buttons do not count.

The name is in the middle. Put it at the left, take it away, or choose other letters, which menus have as well:

```conf
title text = left
font       = Noto Sans Bold 11
```

`fc-list : family` in a terminal shows the fonts that you have. Without the one that you name, a similar one is taken.

Other buttons, or at the other end, and other colors for the windows that are not used now:

```conf
title left          = close
title right         = on-top, everywhere, roll
title color unused  = #303030
line color unused   = #303030
line width          = 2
title filled        = no
```

| Button | What it does |
|---|---|
| `hide` | Puts the window away |
| `fill` | Fills the screen, or goes back |
| `close` | Closes it |
| `roll` | Shows only the title, or all of the window again |
| `everywhere` | Shows it on every workspace, or no longer |
| `on-top` | Keeps it in front of the others, or no longer |
| `menu` | Asks the desktop for the menu of the window. Without a desktop that has one nothing happens |

With `title filled = no` a window that fills the screen has no title. Super+Down makes it smaller again.

For no titles at all:

```conf
titles = no
```

`luminus-plain`, which needs no graphics card, has no shadows and no blur. Everything else is the same.

## Blur

A bar or a menu can ask for blur behind it, so that it looks like glass. That is much work for a weak graphics card:

```conf
blur = auto   # or yes, or no
```

With `auto` the blur goes while a screen gets most of its pictures too late, and is tried again after 10 seconds. When
it was too much again, the next try is after 20 seconds, and so on up to 640. What a game needs does not count. Programs
hear of it, and can draw something that is less clear then. `luminus get frames` says whether there is
[blur now](scripts.md#get).

## Moving and resizing with the mouse

```conf
edge pull     = 20
edge snap     = 10
pull off      = 40
border grip   = 12
border corner = 40
double click  = 600
```

A window that you move or resize stops for a moment at the edges of the screen and of other windows, with the `gap`
between them. The larger `edge pull` is, the harder it holds, and with `0` nothing does. `edge snap` says how near to
the edge of the screen the pointer has to come for a window to fill a half, and `pull off` how far you pull until such a
window comes off again.

## Nothing that moves by itself

```conf
animations = no
```

A window that goes to a half, fills the screen or comes back moves there within an eighth of a second, and a workspace
goes the rest of the way when your fingers let go. With this line both are there at once. Nothing has to wait for them
in any case: keys and clicks count for the new place from the beginning.

## Which window has the keyboard

```conf
focus       = pointer
focus raise = 300
```

With `click` you click a window to use it. With `pointer` it is enough to move there, and the window stays behind
others. With `focus raise` it comes to the front after so many milliseconds.

## Keyboards

```conf
keyboard layout  = us, th
keyboard variant =
keyboard options = caps:escape
keyboard repeat  = 40
keyboard delay   = 300
keyboard numbers = yes
```

Super+Space goes to the next layout. With `keyboard remember = window` each window keeps its own: you write Thai in one
and English in the other, and do not have to go back and forth. The names are those of XKB, and `man xkeyboard-config`
lists them. If there is no such layout, Luminus says so in its log and keeps the one before. `luminus check` does not
know the layouts.

Keys such as Super+Q also work while you type Thai or Russian: where a key has no Latin letter, its place on an English
keyboard counts.

## Mice and touchpads

```conf
mouse speed      = -20
mouse even       = yes
touchpad natural = yes
touchpad tap     = yes
```

Some people like these better:

```conf
mouse scroll way       = button
mouse scroll button    = back
touchpad click         = fingers
touchpad tap order     = middle-right
touchpad drag lock     = yes
touchpad drag fingers  = three
touchpad rest          = mouse
key XF86TouchpadToggle = touchpad
```

- A trackball without a wheel scrolls while you hold a button and move the ball. With `mouse scroll lock` you press it
  once and do not hold it.
- `mouse curve` says yourself how fast the pointer goes. The first number is a step, in units of the device for each
  millisecond. Then come 2 to 64 speeds: that for a hand that rests, that for one step, for two, and so on. With
  `mouse curve = 1 0 1 3 6` a slow hand is exact and a fast one goes far. `mouse speed` and `mouse even` do not count
  then. `mouse scroll curve`, `touchpad curve` and `touchpad scroll curve` are the same for these.
- `mouse angle = 20` is for a mouse or a trackball that lies turned in your hand.
- `touchpad click` is about pressing the touchpad down: `areas` has the buttons at its lower edge, and with `fingers`
  two of them are the right button. `usual` is what the driver finds best for it.
- With `touchpad drag fingers` three or four fingers drag, and then swipes with as many do not come.
- `touchpad rest = mouse` lets the touchpad rest while a mouse is there. The action `touchpad` switches it off and on.

> [!NOTE]
> These settings go to libinput. The tests see that it is told the right things, but nobody has tried them on a real
> mouse or touchpad yet. What a device cannot do is left out.

## One device

```conf
device Logitech*         = speed -20, natural yes, scroll 150
device *Touchpad*        = tap no, scroll way edge
device "Old mouse"       = off
device ELAN Touchscreen  = screen eDP-1, turn left
device Wacom*Pen         = screen HDMI-A-1, area 0% 0% 50% 100%, pressure 10% 90%
```

`luminus get devices` has the names. A `*` stands for any letters, and capital letters make no difference. A line takes
what is [in the table](#all-settings) behind `mouse` and `touchpad`, without that word, and these:

| Word | What it does |
|---|---|
| `off` | Nothing comes from this device |
| `screen HDMI-A-1` | A touchscreen or a tablet belongs to this screen |
| `area 0% 0% 50% 100%` | Only this part of it is used, and reaches all of the screen: its left, upper, right and lower end |
| `turn left` | The device itself lies on its side: `left`, `right`, `over` or `none`. When you turn a screen, its touchscreen goes along without this |
| `calibrate 1 0 0 0 1 0` | The six numbers of a calibration, as those of `LIBINPUT_CALIBRATION_MATRIX`. They come on top of what the system has |
| `pressure 10% 90%` | From where on the pressure of a pen counts, and where it is all of it |

If several lines fit, all of them count, and the last one that names a thing wins. The places and the pressure were
tried in the tests, with a touchscreen and a pen that exist only there.

## The pointer

```conf
cursor theme = Adwaita
cursor size  = 32
cursor hide  = 5
```

With `cursor hide` it is gone when nobody has moved it for so many seconds, and with `cursor hide typing = yes` as soon
as somebody types. It comes back with the next move, click or turn of the wheel.

Programs draw their own pointer, and read these when they start. Start them again to see the change there.

## Help for hands

```conf
sticky keys      = shift
slow keys        = 200
bounce keys      = 150
mouse keys       = yes
mouse keys speed = 400
rest click       = 800
key super+f9     = sticky-keys
key super+f10    = rest-click next right
```

All of this is off until you ask for it. An action with the same name switches each of them, and counts until you change
that setting.

- **Sticky keys**: tap Shift, Ctrl, Alt, Super or AltGr, and it counts for the next key or click. Tap it twice and it
  counts until you tap it once more. Held together with another key they do what they always do. With `sticky keys =
  shift` five quick taps of Shift switch this on and off. While it is on, Super alone does not open the launcher.
- **Slow keys**: a key counts only once you have held it for so many milliseconds.
- **Bounce keys**: the same key does not count again within so many milliseconds.
- **Mouse keys**: the numbers at the right side of the keyboard move the pointer, faster the longer you hold them. `5`
  clicks, `+` clicks twice, `0` holds the button and `.` lets go. `/`, `*` and `-` choose the left, the middle and the
  right button. While the screens are locked they type, since a password may need them.
- **Rest click**: the pointer clicks when it has moved and then rests. `rest-click next` says what the next click is:
  `right`, `middle`, `double`, or `hold` to drag something until the pointer rests again.

Except for the mouse keys they also work on a lock screen. What you had tapped before does not count there. Shift, Ctrl
and their like are never slow, but a tap that is too short does not make them sticky. Keyboards of programs, such as
those on the screen, are left alone.

> [!NOTE]
> Nothing on the screen shows which of them is on. This was tried in tests with a keyboard and a mouse that exist only
> there, and not by people who need it: [tell us](problems.md#tell-of-a-problem) what is missing.

## Another file

```sh
luminus --config ~/other.conf
luminus check ~/other.conf
```

With `--config none` there is no file, and also no title on any window.
