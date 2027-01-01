# Keys and actions

```conf
key super+b       = run firefox
key super+q       = close
key super+x       = size 50%x100%, place 0 0
key super+left    = none
key f9 repeat     = volume down
```

A key stands on the left, and what it does on the right. Everything on the right is an **action**. The same actions work
in [rules for windows](rules.md) and with [`luminus do`](scripts.md), so you learn them only once.

## Several things with one key

Commas stand between them, up to 16. They happen from the left to the right:

```conf
key super+c = maximize off, size 1200x800, center
```

`run` takes everything to the end of the line, commas too, so it comes last:

```conf
key super+n = workspace 3, run notify-send "Hello, you"
```

## The names of keys

- Before a `+` stands `super` (or `win`), `ctrl` (or `control`), `alt` or `shift`.
- These keys have names: `return` or `enter`, `escape` or `esc`, `space`, `tab`, `backspace`, `delete`, `insert`,
  `home`, `end`, `page-up`, `page-down`, `left`, `right`, `up`, `down`, `print`, `menu`, `plus`, `equal`, `hash`.
- These are on many laptops: `volume-up`, `volume-down`, `volume-mute`, `microphone-mute`, `play`, `play-next`,
  `play-previous`, `brightness-up`, `brightness-down`.
- Letters, digits and signs stand for themselves, in any language: `super+q`, `super+?`, `super+ก`.
- Any other name of XKB works too, such as `f5` or `XF86Calculator`.
- `super` alone is a tap on the key: it counts when nothing else happens meanwhile.

### Words behind a key

```conf
key f9 repeat           = volume down
key super+v             = run wpctl set-mute @DEFAULT_AUDIO_SOURCE@ 0
key super+v release     = run wpctl set-mute @DEFAULT_AUDIO_SOURCE@ 1
key super+m locked      = volume mute
key super+f12 always    = all-keys off, workspace last
```

| Word | What it does |
|---|---|
| `repeat` | It goes on as long as you hold the key |
| `release` | It happens when the key goes up. The same key may do something else when it goes down |
| `locked` | It also works [while the screens are locked](#while-the-screens-are-locked) |
| `always` | It also works while [a window has all keys](#all-keys-for-one-window), or while a launcher keeps the keyboard |
| `place` | It is the key at this place of an English keyboard, whatever is written on it |
| `letter` | It is the key with this letter, also with `keys by place` |

Several of them may stand there, such as `key f9 repeat always`.

### By letter or by place

```conf
keys by place = yes
```

Usually `super+z` is the key that writes a z. On a French or a German keyboard that is somewhere else than on an English
one. With this line all keys go by their place, so that your hand always does the same thing.

## While the screens are locked

```conf
key super+m locked = volume mute
key super+c locked = run playerctl stop
```

The keys that are made for the volume, the microphone, the light and the music work then as well, as long as they do
such a thing. Super+Space goes to the next layout. No other key does anything.

With `locked` behind it another key works, too. It may change the sound, the light, the music, the layout and the
magnifier, use `screens`, `lock` and `ask`, and `run` what you write there. Whoever stands before the locked screens can
press that key, so write only what everybody may do. What it starts opens below the lock, and does not get the keyboard.

Everything else is wrong behind `locked`, and `luminus check` says so: such a key neither opens a terminal nor closes a
window.

## All keys for one window

A window with another computer in it needs keys such as Alt+Tab itself. Its program may ask for all keys, and has them
while you use that window. **Super+Escape** takes them back, and gives them again. No setting changes that. `all-keys`
does the same for any window:

```conf
key super+k            = all-keys
window firefox         = all-keys off
programs take keys     = no
```

What you said last counts for this window, whatever its program asks for later. The last line is for all programs.

Hyper and Meta are no keys of their own here: on most keyboards they are the same as Super and Alt.

## Take keys away

```conf
key super+left = none
```

Now Super+Left goes to the program. To begin with no keys at all:

```conf
usual keys = no
```

## Mice, touchpads, corners and edges

They do the same things as keys:

```conf
mouse super+middle    = close
mouse super+scroll-up = volume up
mouse back            = workspace previous
swipe 3 up            = windows next
pinch 4 in            = show-desktop
corner top-left       = show-desktop
touch left            = workspace previous
```

- A mouse has `left`, `middle`, `right`, `back`, `forward`, `scroll-up`, `scroll-down`, `scroll-left` and
  `scroll-right`. Programs need most of them, so only `back` and `forward` can stand without a key.
- With `always` at the end, such as `mouse super+back always = all-keys off`, it also counts while
  [a window has all keys](#all-keys-for-one-window), or while a launcher keeps the keyboard.
- `move` and `resize` follow a button as long as it is held on a window.
- `double-left`, `double-middle` and `double-right` are two clicks within `double click` milliseconds. The first of them
  still does what one click does.
- A swipe and a pinch have three or four fingers. Programs get those that mean nothing here. A swipe to the next
  workspace moves along with the fingers.
- A corner counts when the pointer rests in it for `corner delay`, and not while a window is fullscreen.
- `none` gives one of the usual ones back to the programs, such as `swipe 3 left = none`.

With `title`, `border` or `desktop` before it a line only counts there, and needs no key, because no program waits for
the mouse in these places:

```conf
mouse title scroll-up    = roll
mouse title scroll-down  = unroll
mouse title middle       = lower
mouse title double-left  = maximize across
mouse border middle      = on-top
mouse desktop right      = menu
mouse desktop scroll-up  = workspace previous
```

- They mean the window below the pointer, also when another one is used.
- `title` is only a title that Luminus or your desktop draws, beside its buttons and tabs. The wheel also counts on
  these.
- `desktop` is where there is no window, no bar and no other program. A program that draws the picture behind the
  windows gets the mouse itself.
- What stands here goes before what the title does by itself, and `none` takes that away, such as
  `mouse title double-left = none`.

## On or off

Actions with `[on|off]` in the table change to the other state. With a word behind them they do not:

```conf
key super+m       = maximize
key super+shift+m = maximize on
```

## Sizes and places

```conf
key super+x = size 800x600
key super+y = size 50%x100%, place 0 0
key super+z = place 100% 100%
```

A number is in points, and a `%` is a part of the screen without its bars. The place is counted from the upper left
corner, and `100%` is at the other edge. Windows that fill the screen or arrange themselves keep their place.

## Your own parts of the screen

```conf
region left-third = 0% 0% 33% 100%
region middle     = 33% 0% 34% 100%
region notes      = 67% 50% 33% 50%

key super+ctrl+1  = fill region left-third
key super+ctrl+2  = fill region middle
```

These are the left end, the upper end, the width and the height, in parts of the screen without its bars or in points.
Between two regions that meet lies the `gap`, as between two halves.

Hold Shift while you move a window with the mouse: the region below the pointer is shown, and the window goes there when
you let go. Where several lie above each other it is the smallest one. `region key` takes another key for it, or `none`.
When you change the line of a region, the windows that fill it go along.

## Start a program, or go to it

```conf
key super+f = use firefox else run firefox
```

This goes to a window of Firefox if there is one, and to the next one when you press it again. What you write is the
name of the program, as `luminus get windows` shows it in `program`. A `*` stands for any letters.

## Windows that arrange themselves

```conf
key super+t = arrange next
key super+w = widen
key super+j = join
```

Each workspace has a way of its own, and `arrange next` goes through them:

1. **Free**: each window stays where you put it.
2. **Halves**: each new window takes half of what is left.
3. **Main**: a large one, and all others beside it.
4. **Row**: columns beside each other, in a row that may be longer than the screen. `widen` gives a column another
   width, and `join` puts a window into the column on its left, or takes it out.
5. **One**: one window at a time.

`look left` and its sisters go to the window there, and `snap left` changes places with it. `float` lets one window go
free. Dialogs, windows with only one size, and those that are on top are always free.

## Tabs

```conf
key super+g         = tabs
key super+page-down = tab next
```

`tabs` puts the window together with the one behind it, whatever programs they are of. Press it again to take it out.
With the mouse, rest one window on the title of the other. A click with the middle button on a tab closes it. Up to 16
windows share one place.

## Put a window aside

```conf
key super+alt+s = aside
key super+s     = aside show
```

Put a player or your notes aside. Then `aside show` calls them on whatever workspace you are, and sends them away again.

## Choose a window

As long as you hold Alt after Alt+Tab, the arrows, Tab and Shift+Tab go on to other windows. Enter takes the one that is
chosen, F4 closes it, and Escape leaves all as it was. The chosen window is shown in front, with a line around it. Of
one that was put away you see the place. A list with the names of all windows is there as well, and a
click on a name takes that window. `choice list = no` takes the list away, and `choice outline = no` the line. A
[desktop](protocol.md) shows a list of its own instead of both.

With `move` and `resize` the arrows go by 16 points, or with Shift by one.

## Menus

- **Super+X**, or a click with the right button beside all windows, opens a menu with your programs, a picture of the
  screen, the lock, and how to leave.
- **Super+Tab** opens a list of all windows. Type a part of a title and press Enter to go there.
- **Alt+Space**, or a click with the right button on a title, opens the menu of a window.

You can put your own lines on top of the first one. Behind the `=` stands what a key could do as well:

```conf
menu My files   = run thunar
menu Two halves = snap left, look next, snap right
```

With ` > ` between names there is a menu in the menu, as deep as you like:

```conf
menu Office > Letters = run libreoffice --writer
menu Office > Tables  = run libreoffice --calc
```

| In a menu | What it does |
|---|---|
| Up, Down, Home, End, Page Up, Page Down | Go to another line |
| Enter, or a click | Does what the line says |
| Letters | Leave only the lines that have them, also those of menus in the menu |
| Backspace | Takes the last letter back |
| Right and Left | Go into a menu and out of it |
| Escape, or a click beside the menu | Closes it |

Luminus draws these menus itself, with the colors and the `font` of the titles. With `menus = launcher` the program that
`launcher` uses shows them as a list, such as `fuzzel`. A desktop shows menus of its own instead. A line of the menu
cannot use `run trusted`, unless [you trust all programs](share.md).

## The usual keys

They are there without being written down. This table is written by the program itself.

<!-- keys: written by tests/documents.sh -->
| Key | Action |
|---|---|
| `super` | `launcher` |
| `super+return` | `terminal` |
| `super+space locked` | `layout next` |
| `super+shift+space locked` | `layout previous` |
| `print` | `picture` |
| `shift+print` | `picture area` |
| `super+l` | `lock` |
| `volume-up repeat` | `volume up` |
| `volume-down repeat` | `volume down` |
| `volume-mute` | `volume mute` |
| `microphone-mute` | `microphone mute` |
| `brightness-up repeat` | `brightness up` |
| `brightness-down repeat` | `brightness down` |
| `play` | `play` |
| `play-next` | `play next` |
| `play-previous` | `play previous` |
| `alt+tab` | `windows next` |
| `alt+shift+tab` | `windows previous` |
| `` alt+` `` | `windows same next` |
| `` alt+shift+` `` | `windows same previous` |
| `alt+f4` | `close` |
| `alt+space` | `menu` |
| `alt+f7` | `move` |
| `alt+f8` | `resize` |
| `super+x` | `menu desktop` |
| `super+tab` | `menu windows` |
| `super+d` | `show-desktop` |
| `super+ctrl+t` | `on-top` |
| `super+ctrl+a` | `everywhere` |
| `super+ctrl+up` | `roll` |
| `super+ctrl+down` | `unroll` |
| `super+left` | `snap left` |
| `super+right` | `snap right` |
| `super+up` | `snap up` |
| `super+down` | `snap down` |
| `super+t` | `arrange next` |
| `super+f` | `float` |
| `super+w` | `widen` |
| `super+j` | `join` |
| `super+alt+left` | `look left` |
| `super+alt+right` | `look right` |
| `super+alt+up` | `look up` |
| `super+alt+down` | `look down` |
| `super+s` | `aside show` |
| `super+alt+s` | `aside` |
| `super+g` | `tabs` |
| `super+page-down` | `tab next` |
| `super+page-up` | `tab previous` |
| `super+shift+page-down` | `tab take next` |
| `super+shift+page-up` | `tab take previous` |
| `super+ctrl+left` | `workspace previous` |
| `super+ctrl+right` | `workspace next` |
| `super+ctrl+shift+left` | `workspace take previous` |
| `super+ctrl+shift+right` | `workspace take next` |
| `super+ctrl+d` | `workspace add` |
| `super+ctrl+f4` | `workspace remove` |
| `` super+` `` | `screen next` |
| `super+o` | `screen take next` |
| `super+shift+o` | `screen swap` |
| `super+shift+right` | `screen take next` |
| `super+shift+left` | `screen take previous` |
| `super+p` | `stage` |
| `super+shift+p` | `stage hold` |
| `super+1` to `super+9` | `workspace 1` to `workspace 9` |
| `super+shift+1` to `super+shift+9` | `workspace take 1` to `workspace take 9` |
| `mouse super+left` | `move` |
| `mouse super+right` | `resize` |
| `mouse desktop right` | `menu desktop` |
| `swipe 3 left` | `workspace next` |
| `swipe 3 right` | `workspace previous` |
<!-- end -->

## All actions

`luminus actions` shows the same list. A `#` stands for a number from 1 on. This table is written by the program itself.

<!-- actions: written by tests/documents.sh -->
| Action | What it does |
|---|---|
| `windows next` | Choose a window as long as the key beside it is held, such as Alt |
| `windows previous` | The same backwards |
| `windows same next` | Choose among the windows of the same program |
| `windows same previous` | The same backwards |
| `windows all next` | Choose among the windows of all workspaces |
| `windows all previous` | The same backwards |
| `windows here next` | Choose among those of this screen |
| `windows here previous` | The same backwards |
| `close` | Close the window |
| `kill` | End the program of the window at once. What is not saved is lost |
| `menu` | Show the menu of the window, or that for all else when there is none |
| `menu desktop` | Show a menu with programs, what the lines with "menu" add, and how to leave |
| `menu end` | Ask whether to end Luminus and all programs in it |
| `menu windows` | Show a list of all windows to choose one |
| `move` | Move the window with the arrows, or the mouse. Enter keeps it, Escape takes it back |
| `resize` | Change the size of the window with the arrows, or the mouse |
| `show-desktop` | Put all windows away, or bring them back |
| `on-top [on\|off]` | Keep the window in front of all others, or no longer |
| `on-bottom [on\|off]` | Keep the window behind all others, or no longer |
| `raise` | Put the window in front of the others, until another one is used |
| `lower` | Put it behind the others. It keeps the keyboard |
| `everywhere [on\|off]` | Show the window on every workspace, or no longer |
| `roll` | Show only the title of the window |
| `unroll` | Show all of the window again |
| `snap left` | Put the window on the left half of the screen |
| `snap right` | On the right half |
| `snap up` | On the upper half, or the whole screen |
| `snap down` | On the lower half, or back to where it was |
| `fill` | Put the window on a half or a quarter of the screen, such as "fill left" or "fill up-right", or into one of your regions with "fill region wide" |
| `back` | Take the window back to where it was before it filled something |
| `go` | Move the window up to the next edge, such as "go left", past all windows with "go left far", or by "go left 50" points or "go up 10%" of the screen |
| `grow` | Move one side of the window out to the next edge, such as "grow left", or by "grow down 50" |
| `shrink` | Move one side of the window in, such as "shrink left" or "shrink down 10%" |
| `fit` | Make a window that is larger than the screen fit on it |
| `arrange next` | Let the windows of the workspace arrange themselves in another way, or not at all |
| `float [on\|off]` | Let the window go free, or arrange it again |
| `widen` | Give the window another width among those that arrange themselves |
| `join` | Put the window into the column beside it, or take it out |
| `look left` | Use the window to the left of this one |
| `look right` | To the right |
| `look up` | Above |
| `look down` | Below |
| `look next` | Use the window that has waited longest, so that all have their turn |
| `look previous` | The one that was used before |
| `look pointer` | The one below the pointer |
| `look nowhere` | No window, so that none gets what is typed |
| `aside show` | Call the windows that were put aside, or send them away |
| `aside [on\|off]` | Put the window aside, or take it back |
| `tabs` | Put the window into the tabs of the one behind it, or take it out |
| `tab next` | Go to the next tab |
| `tab previous` | To the one before |
| `tab take next` | Move the tab to the right |
| `tab take previous` | To the left |
| `workspace previous` | Go to the workspace on the left |
| `workspace next` | To the one on the right |
| `workspace take previous` | Take the window along to the workspace on the left |
| `workspace take next` | To the one on the right |
| `workspace previous used` | Go to the next one on the left that has windows |
| `workspace next used` | On the right |
| `workspace last` | Go back to the workspace that was shown before |
| `workspace take last` | Take the window along there |
| `workspace send previous` | Send the window to the workspace on the left, and stay here |
| `workspace send next` | To the one on the right |
| `workspace send last` | To the one that was shown before |
| `workspace to` | Go to the workspace with this name, such as "workspace to Mail" |
| `workspace take to` | Take the window along to the workspace with this name |
| `workspace send to` | Send the window to the workspace with this name, and stay here |
| `workspace add` | Make another workspace |
| `workspace remove` | Remove the workspace. Its windows go to the one before it |
| `screen next` | Go to the next screen |
| `screen take next` | Take the window to the next screen |
| `screen swap` | Swap the windows of two screens |
| `screen take previous` | Take the window to the screen before |
| `screen go` | Go to the screen "left", "right", "up" or "down" from here, or "screen go HDMI-A-1" |
| `screen take` | Take the window there, such as "screen take right" |
| `screen add` | Add a screen that only programs see, to send its picture away, such as "screen add 1280x720" |
| `screen remove` | Remove the one that was added last |
| `screens [on\|off]` | Switch all screens on or off. They are on again as soon as somebody types or moves something |
| `stage` | Make the screen a stage for others to look at, or no longer |
| `stage hold` | Hold the picture of the stage still, or no longer |
| `maximize [on\|off]` | Let the window fill the screen, or not |
| `maximize across [on\|off]` | Only from the left to the right, or not |
| `maximize down [on\|off]` | Only from the top to the bottom, or not |
| `fullscreen [on\|off]` | Without the bars and its title, or not |
| `hide [on\|off]` | Put the window away |
| `title [on\|off]` | Let the window have a title, or none |
| `fixed [on\|off]` | Let neither the pointer nor a bar move the window, or no longer |
| `wishes [on\|off]` | Let the program itself bring the window to the front or move it, or not |
| `listed [on\|off]` | Let bars show the window, or not |
| `choosable [on\|off]` | Let Alt+Tab come to the window, or not |
| `all-keys [on\|off]` | Give all keys and buttons to the window, such as one with another computer in it, except for the key of this and Super+Escape |
| `pointer hide` | Hide the pointer until it moves |
| `pointer scroll [on\|off]` | Let the mouse scroll in place of moving the pointer, or not |
| `pointer` | Put the pointer into the middle with "pointer window" or "pointer screen", or somewhere else in it, such as "pointer window 100% 0%" or "pointer screen 10 -10" |
| `touchpad [on\|off]` | Let the touchpad rest, or use it again. It counts until the settings are read again |
| `sticky-keys [on\|off]` | Let Shift, Ctrl, Alt and Super count for the next key when you tap them, or no longer |
| `slow-keys [on\|off]` | Let keys count only when you hold them for a moment, or at once |
| `bounce-keys [on\|off]` | Do not let the same key count again at once, or do |
| `mouse-keys [on\|off]` | Let the numbers at the right side of the keyboard move the pointer, or type |
| `rest-click [on\|off]` | Let the pointer click when it has moved and rests, or no longer |
| `rest-click next left` | Let it click as usual the next time |
| `rest-click next right` | With the right button, the next time only |
| `rest-click next middle` | With the middle button |
| `rest-click next double` | Twice |
| `rest-click next hold` | Hold the left button, to drag something. It lets go when the pointer rests again |
| `zoom in` | Show what is near the pointer larger |
| `zoom out` | Less large, and in the end as usual |
| `zoom [on\|off]` | As large as the last time, or as usual |
| `if` | Do something when the window is so: "if maximized then back else fill left" |
| `each` | Do something with all windows that are so: "each program foot and not used do hide". Behind "else" is what to do when there are none |
| `use` | Go to a window of this program. "use firefox else run firefox" starts it when there is none |
| `center` | Put the window into the middle of the screen |
| `size` | Give the window a size, such as "size 800x600" or "size 50%x100%" |
| `place` | Put the window there, such as "place 0 0" or "place 100% 50%", below the pointer with "place pointer", where it covers the least with "place free", or "place usual" as a new one |
| `workspace #` | Go to the workspace with this number |
| `workspace take #` | Take the window along to the workspace with this number |
| `workspace send #` | Send the window to this workspace, and stay here |
| `layout next` | Type with the next layout of the keyboard |
| `layout previous` | With the one before |
| `terminal` | Open a terminal: that of $TERMINAL, or the first one that is installed |
| `launcher` | Open a list of all programs |
| `lock` | Lock the screens. This needs a program such as swaylock |
| `picture` | Keep a picture of the screen in the folder Pictures. This needs grim |
| `picture area` | The same with a part of it, that you choose with the mouse. This needs slurp as well |
| `volume up` | Make it louder |
| `volume down` | Less loud |
| `volume mute` | Turn the sound off or on |
| `microphone mute` | The microphone off or on |
| `brightness up` | Make the screen brighter |
| `brightness down` | Less bright |
| `play` | Let the music play, or pause |
| `play next` | Play what comes next |
| `play previous` | Or what was before |
| `run trusted` | Start a program that may see the screen, type for you and hear every key |
| `run` | Start a program: everything to the end of the line belongs to it |
| `ask` | Ask the programs of the desktop for something that they know, such as Plumora |
| `animation` | Show on the window what is seen for an event, such as "animation minimize". Nothing else happens to it |
| `reload` | Read the settings again, which also happens whenever they are saved |
| `end` | End Luminus and all programs in it |
| `none` | Nothing: this takes a usual key away |
<!-- end -->

`if` and `each` ask what a window is like. `not` stands before one of these, and `and` or `or` between them:

<!-- asked: written by tests/documents.sh -->
`window`, `maximized`, `maximized across`, `maximized down`, `fullscreen`, `filling up-left`, `hidden`, `rolled`, `on-top`, `on-bottom`, `everywhere`, `aside`, `arranged`, `dialog`, `titled`, `used`, `seen`, `alone`, `program fire*`, `title *mail*`, `workspace 2`, `screen HDMI-A-1`
<!-- end -->

```conf
key super+m = if maximized then back else maximize
key super+k = each program foot and not used do hide
```

Some of these need another program: `volume` and `microphone` use `wpctl`, `brightness` uses `brightnessctl`, `play`
uses `playerctl`, and `launcher` and `menu` one of `fuzzel`, `wofi`, `rofi`, `wmenu` or `bemenu`. `ask` does nothing
without a desktop. `picture` uses `grim`, and `slurp` for a part of the screen, and `lock` one of `swaylock`,
`hyprlock`, `gtklock` or `waylock`.

A script cannot use `picture` and `run trusted`: [this is why](share.md#who-may-see-the-screen).
