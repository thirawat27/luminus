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
- A line that is wrong is left out, and all others still work. `luminus check` says what is wrong.
- A remark begins with `#` and a space, also behind a setting. `#1e90ff` without a space is a color.
- Capital letters make no difference in names. Spaces around the `=` do not matter.
- If the same setting or key is there twice, the last one counts.
- Yes and no can also be `on` and `off`, or `true` and `false`.
- Sizes are in points. On a screen with the scale 2 a point has two dots.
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
| `screen HDMI-A-1 = scale 1.5` | [Size, scale and place](screens.md#size-scale-and-place) of a screen |
| `start = waybar` | A program that begins together with Luminus. It does not begin again when you save the file |
| `start trusted = fcitx5` | The same for one that [may see the screen and type](share.md#who-may-see-the-screen) |
| `away 5 minutes = lock` | [What happens when nobody is there](start.md#when-nobody-is-there) |
| `environment MOZ_ENABLE_WAYLAND = 1` | A variable for all programs that start from then on |

## All settings

This table is written by the program itself.

<!-- settings: written by tests/documents.sh -->
| Setting | It takes | Without it | What it is |
|---|---|---|---|
| `workspaces` | 1 to 32 | `4` | How many workspaces each screen has from the beginning |
| `gap` | 0 to 200 | `8` | The room around windows that share a screen, in points |
| `corners` | 0 to 40 | `12` | How round the corners of windows are |
| `edge pull` | 0 to 100 | `8` | How strongly the edges of the screen and of other windows hold a window that the mouse moves or resizes, in points. 0 is not at all |
| `edge snap` | 0 to 200 | `4` | How near to an edge of the screen the pointer has to come for a window to fill a half, a quarter or all of it. 0 is never |
| `region key` | none, shift, ctrl, alt or super | `shift` | The key that is held while the mouse moves a window to drop it into a region |
| `pull off` | 0 to 1000 | `16` | How far a window that fills something has to be pulled until it comes off |
| `border grip` | 0 to 50 | `8` | How far outside of a window with a title its border can still be held to resize it |
| `border corner` | 0 to 200 | `20` | How far from a corner of a window both of its edges are held at once |
| `double click` | 50 to 2000 | `400` | How many milliseconds may lie between both clicks on a title |
| `shadows` | yes or no | `yes` | Whether windows have shadows |
| `shadow size` | 0 to 100 | `28` | How far the shadow of the window that is used reaches. That of the others is smaller |
| `shadow color` | a color | `#1e1c3c` | The color of the shadows |
| `titles` | yes or no | `yes` | Whether windows that do not draw a title themselves get one, with buttons to hide, fill and close |
| `title height` | 20 to 80 | `36` | How high they are |
| `title color` | a color | `#42434e` | What they are made of |
| `title color unused` | a color | empty | The same for windows that are not used now. Empty is as above |
| `title buttons` | a color | `#f7f7fa` | The color of the buttons and tabs on them |
| `title buttons unused` | a color | empty | The same for windows that are not used now. Empty is as above, but a little weaker |
| `title left` | a list of hide, fill, close, menu, roll, everywhere and on-top | empty | Which buttons are at the left end of a title |
| `title right` | a list of hide, fill, close, menu, roll, everywhere and on-top | `hide, fill, close` | Which ones are at the right end |
| `title filled` | yes or no | `yes` | Whether windows that fill the screen keep their title. Those with tabs always do |
| `line color` | a color | `#565866` | The color of the thin line around windows with a title |
| `line color unused` | a color | empty | The same for windows that are not used now. Empty is as above |
| `line width` | 0 to 20 | `1` | How wide that line is |
| `focus` | click or pointer | `click` | Which window has the keyboard: the one that was clicked, or the one below the pointer |
| `focus raise` | 0 to 10000 | `0` | With "focus = pointer", after so many milliseconds that window comes to the front. 0 is never |
| `animations` | yes or no | `yes` | Whether anything moves by itself: windows that go to their new place, and workspaces when the fingers let go |
| `choice outline` | yes or no | `yes` | Whether Alt+Tab brings the chosen window to the front, with a line around it, when no desktop shows a list |
| `trust` | chosen or all | `chosen` | Which programs may see the screen, type for you and hear every key: those behind "start trusted" and "run trusted", or all that are not in a sandbox |
| `sharing` | yes or no | `yes` | Whether a program such as a browser can ask to show a screen to others. You choose which one each time. It counts when Luminus starts |
| `usual keys` | yes or no | `yes` | Whether the keys, buttons and swipes at the end of this file are there without being written down |
| `keyboard layout` | text | empty | One or more layouts, such as "us, th". Super+Space goes to the next one. Empty is that of the system |
| `keyboard variant` | text | empty | A variant for each of the layouts, such as "dvorak," |
| `keyboard options` | text | empty | Options of XKB, such as "caps:escape, grp:alt_shift_toggle" |
| `keyboard repeat` | 0 to 200 | `25` | How often a key that is held comes again in a second. 0 is never |
| `keyboard delay` | 50 to 5000 | `600` | After how many milliseconds that begins |
| `keyboard numbers` | yes or no | `no` | Whether the keys on the right of a keyboard write numbers from the beginning |
| `mouse speed` | -100 to 100 | `0` | From -100 to 100 |
| `mouse even` | yes or no | `no` | Whether the pointer goes the same way however fast the hand is, which some like for games |
| `mouse natural` | yes or no | `no` | Whether the wheel moves the page and not the view |
| `mouse left-handed` | yes or no | `no` | Whether the buttons are the other way around |
| `mouse scroll` | 10 to 1000 | `100` | How far the wheel scrolls, in percent |
| `mouse middle` | yes or no | `no` | Whether both buttons at once are the middle one |
| `touchpad speed` | -100 to 100 | `0` | From -100 to 100 |
| `touchpad even` | yes or no | `no` | Whether the pointer goes the same way however fast the finger is |
| `touchpad natural` | yes or no | `yes` | Whether two fingers move the page and not the view |
| `touchpad left-handed` | yes or no | `no` | Whether the buttons are the other way around |
| `touchpad scroll` | 10 to 1000 | `100` | How far two fingers scroll, in percent |
| `touchpad tap` | yes or no | `yes` | Whether a tap is a click, one with two fingers the right button and one with three the middle one |
| `touchpad drag` | yes or no | `yes` | Whether a tap and a finger that stays afterwards drag |
| `touchpad typing` | yes or no | `yes` | Whether the touchpad rests while somebody types |
| `cursor theme` | text | empty | The name of the pictures of the pointer. Empty is that of the system |
| `cursor size` | 8 to 256 | `24` | How large they are |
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

Luminus draws a title for each window that does not draw one itself, with three buttons: hide, fill and close. The
titles have no text. A desktop can [draw them in another way](titles.md), and then these colors and buttons do not count.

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
between them. The larger `edge pull` is, the harder it holds, and with `0` nothing does. `edge snap` says how near to the
edge of the screen the pointer has to come for a window to fill a half, and `pull off` how far you pull until such a
window comes off again.

## Nothing that moves by itself

```conf
animations = no
```

A window that goes to a half, fills the screen or comes back moves there within an eighth of a second, and a workspace
goes the rest of the way when your fingers let go. With this line both are there at once. Nothing has to wait for them in
any case: keys and clicks count for the new place from the beginning.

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

Super+Space goes to the next layout. The names are those of XKB, and `man xkeyboard-config` lists them. If there is no
such layout, Luminus says so in its log and keeps the one before. `luminus check` does not know the layouts.

Keys such as Super+Q also work while you type Thai or Russian: where a key has no Latin letter, its place on an English
keyboard counts.

## Mice and touchpads

```conf
mouse speed      = -20
mouse even       = yes
touchpad natural = yes
touchpad tap     = yes
```

> [!NOTE]
> These settings go to libinput, but nobody has tried them on a real mouse or touchpad yet. What a device cannot do is
> left out.

## The pointer

```conf
cursor theme = Adwaita
cursor size  = 32
```

Programs draw their own pointer, and read these when they start. Start them again to see the change there.

## Another file

```sh
luminus --config ~/other.conf
luminus check ~/other.conf
```

With `--config none` there is no file, and also no title on any window.
