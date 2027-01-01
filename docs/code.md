# The code

```sh
./build/luminus actions | head      # these come from src/settings/action.c
grep -n '"gap"' src/settings/rows.c
```

Everything that a person can do is in the first table, and everything that they can set is in the second one. The file
with all settings, `luminus check`, and the tables in these pages come from there. To find your way, begin with them.

## The folders

| Folder | What is in it |
|---|---|
| `src/main.c` | Starts all parts in their order, and ends them |
| `src/options.c` | What stands behind `luminus` when it starts |
| `src/base` | `server.h` with the data that all parts share, and small tools that need nobody |
| `src/settings` | The file of settings, keys, rules, and the table of actions |
| `src/screen` | Screens, workspaces, and the stage |
| `src/motion` | What moves and how: the tables of events, motions and curves, and the clock of each screen |
| `src/window` | Windows: their places, arranging, tabs, frames and titles |
| `src/input` | Mouse, keys, fingers and the pointer |
| `src/draw` | Everything that calls SceneFX: shadows, blur, and pictures of windows |
| `src/programs` | What programs talk with: Wayland, X11, bars, desktops and scripts |
| `protocol` | The protocols that are not in wayland-protocols |
| `data` | The session and the pages for `man` |
| `tests` | [One program for each subject](tests.md) |

A header says at its top what its part does. Read the headers of a folder first, and the code only where you need it.

## Two programs from one code

`luminus` draws with SceneFX, and `luminus-plain` with wlroots alone. Nearly all that differs is in `src/draw`:
`LUMINUS_EFFECTS` is 1 or 0 there, and what cannot be done is left out.

## How the parts hear of each other

`struct server` holds lists and signals. A part that changes something sends a signal, and does not know who hears it.
`server->events.spaces_change` says that another workspace is shown. The bar, the arranging and `luminus watch` hear it.
A window has signals of its own: `change`, `placed` and `hidden`.

No part may need another one that needs it as well. A check of the project looks for such circles.

## The way of a key

Somebody presses Super+Left:

1. `on_key` in `input/keyboard.c` gets it from wlroots.
2. `shortcut_use` in `settings/shortcut.c` finds the line for it. If there is none, the program gets the key.
3. `orders_do` in `settings/action.c` does each action of the line. For `snap left` that is `deed_snap` in
   `settings/deed.c`, for the window that is used.
4. `snap_toward` in `window/snap.c` knows that this means the left half, and calls `windows_snap` in `window/windows.c`.
5. `window_place` in `window/window.c` asks the program for a picture of the new size, through `programs/xdg.c` or
   `programs/x11.c`. The window does not move yet.
6. The program sends the picture. `window_answered` moves the window, and sends `placed`.
7. The frame, the title and the tabs hear `placed` and go along. `watch.c` tells the scripts.

## The way of a click

1. `on_button` in `input/pointer.c` gets it.
2. `press` in `input/press.c` asks `below_at` in `input/below.c` what lies there.
3. On a program, that gets the click. On a title, `frame_press` in `window/frame.c` says what begins: a move, another
   size, or a button.
4. While the button is held, `input/grab.c` moves the window. When it is let go, `snap_drop` in `window/snap.c` looks
   whether it is at an edge.

## Add an action

1. Write the function in the part that it belongs to, such as `window/desk.c`.
2. Add a line to the table in `settings/action.c`, with its name and its help.
3. Add a test.
4. Write the tables of the pages again: see [Taking part](../CONTRIBUTING.md#the-documents).

It then works for keys, rules and scripts, and `luminus check` knows it.

## Add a setting

1. Add a field to `struct settings` in `settings/settings.h`.
2. Add a line to the table in `settings/rows.c`, with its name, its limits and its help. The last word says where it can
   have a value of its own: for a window, a workspace or a screen, or `FOR_ALL`. Then ask `settings_for(where)` and not
   `settings()`, which knows all of these.
3. Use `settings()->your_field` where it is needed. If something has to be done at once when it changes, listen to
   `server->events.settings_change`.
4. Add a test, and write the tables again.

It is then in the file with all settings, in `luminus check`, in the pages, and in what a desktop hears with
`get_abilities`.

## Motions

Something happens, and is seen as a motion. Three parts do this, and none of them knows the others from the inside:

| Part | What it knows |
|---|---|
| The event, in `motion/events.c` | What happened: a name, and whether something comes, goes or changes its place |
| The motion, in `motion/motions.c` | Where a thing is and how it looks after a part of the time. Nothing of windows |
| The drawing, in `draw/copy.c` | How to show a thing in such a pose. Nothing of time |

`act` in `motion/act.c` brings them together, and `motion/drive.c` has the clock. It goes with the pictures of each screen,
and asks for none while nothing moves. What really happens is done before: a window that is put away is hidden at once, and
only its picture is still on its way. When something turns back, the new motion goes on from where the last one is seen, as
fast as that was.

### Add a motion

1. Write a function in `motion/motions.c`. It gets the stage, its options and how much of the way is done, and changes the
   pose.
2. Add a line to the table there, with its name, what it can do, its options and its help.
3. Write the tables again. The test `motions` tries it with every event by itself.

Nothing else knows the names of motions. If you look for an `if` with one of them, there is none.

Without any code somebody can also write one into the settings: see `motion` in [the settings](settings.md#animations).

### Add an event

1. Add it to `enum event` in `motion/events.h`, and a line to the table in `motion/events.c`, with the motion that it has
   as long as nobody says anything.
2. Call `act` where it happens, with a `struct subject` that says what moves. `programs/layer.c` shows that for a bar. For
   a window there are `move_in`, `move_out` and `move_begin` in `window/moves.c`.
3. Write the tables again. The setting `animation your-event` is there by itself.

## What comes from outside

Files, sockets and programs can send anything. Check each size and each number before you use it. Look at
`programs/talk.c` to see how that is done.
