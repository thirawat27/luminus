# The protocol luminus-shell

```sh
python3 examples/desktop.py luminus ./titles ./my-bar
```

This starts Luminus as a desktop does, with two programs that it trusts. Only such programs see the protocol
[luminus-shell](../protocol/luminus-shell.xml). It has what no protocol has that others know as well:

| Interface | What it is for |
|---|---|
| `luminus_frames_v1` and `luminus_frame_v1` | [Drawing the titles](titles.md) of windows |
| `luminus_desktop_v1` and `luminus_window_v1` | The menu of a window, the list of Alt+Tab, and what windows can do |

Everything else goes through protocols that you know: `wlr-layer-shell` for bars, `ext-workspace` for workspaces,
`ext-foreign-toplevel-list` and `wlr-foreign-toplevel-management` for windows, `wlr-output-management` for screens, and
`ext-background-effect` for blur. Every program sees these.

`capabilities` of `ext-background-effect` changes while programs run: it has `blur` as long as there is any, and nothing
while [the settings](settings.md#blur) or a slow graphics card do not allow it. A program that has asked for blur needs
to do nothing, for it comes back by itself. But it should draw a background that is less clear without it.

A window hears in `configure_bounds` of `xdg-shell` how large it can be beside the bars, without its title and its line.
It hears it again when a bar comes or goes. A new window that wants more room gets only as much as there is, unless it
says that it cannot be so small.

Some protocols that you know are for trusted programs as well: those to see the screen (`wlr-screencopy`,
`wlr-export-dmabuf`, `ext-image-copy-capture`), to type and click (`virtual-keyboard`, `wlr-virtual-pointer`), for input
methods (`input-method`), and for the colors of the screens (`wlr-gamma-control`).

## How a program is trusted

1. The desktop makes a pair of sockets, and starts `luminus --ready <number> --trusted <number>` with one of them.
2. Luminus writes two lines to the file of `--ready` once programs may come: the names for `WAYLAND_DISPLAY` and for
   `DISPLAY`. The second line is empty when there is no Xwayland.
3. For each program that it trusts, the desktop makes another pair of sockets. It sends one end through the first
   socket, as an open file (`SCM_RIGHTS`) together with one byte.
4. It starts the program with the number of the other end in `WAYLAND_SOCKET`. Every program with libwayland takes that
   as its connection.

[desktop.py](../examples/desktop.py) does all of this in a few lines. No name and no password is needed, because nobody
else can reach the socket.

With `--trusted` Luminus leaves some things to the desktop:

- It reads no file of settings, unless `--config` names one.
- It draws no titles.
- `luminus do`, `get` and `watch` do not work. [`get_frames`](#what-the-desktop-can-ask-for) is there instead of
  `luminus get frames`.
- Only programs that it trusts can lock the screens.
- When it cannot draw on this computer it ends with 3, so that the desktop can start `luminus-plain`.

For a test you can also start it with `--trust-all`. Then every program sees all of this, and may type, click and look
at the screen. Never use that for real work.

## What the desktop hears

A program that binds `luminus_desktop_v1` gets a `window` event for each window, and then on the new
`luminus_window_v1`:

1. `identifier`, the same as in `ext-foreign-toplevel-list`, which has the title and the program.
2. `state` with what it is now and what it can do, and `place` with its screen and workspace.
3. `done`. Only now all of it is right, so draw after `done`.

When something changes, the events for it come, and `done` again. After `gone` you destroy the object.

| Event | What to do |
|---|---|
| `menu` | Somebody wants the menu of a window. Show it at this place |
| `can_choose`, then `chosen` | Alt+Tab is held. Show these windows, with the chosen one marked |
| `choice_end` | Hide them again |
| `ask` | A key has an action that is yours, such as `overview` |

`ask` is how a key reaches your program:

```conf
key super+tab = ask overview
```

If a program has bound `luminus_desktop_v1`, it also gets the actions that Luminus would do with a line for the shell,
such as `launcher`, `terminal`, `picture` and `volume up`. `menu` comes as an `ask` when there is no window for it, for
example with `mouse desktop right = menu`: it means the menu of the desktop.

## What the desktop can ask for

`luminus_window_v1` has `use`, `close`, `set` for the states, `take_side` for halves and quarters, `go_to_space`,
`go_to_output`, `move` and `resize`. What cannot be done now is not done, and no error comes. The bits in `can` say what
makes sense in a menu.

`luminus_desktop_v1` has `get_frames` since version 2. A `frames` event for each screen says how long its pictures take,
and what is in the way of a window that could go to the screen directly. Then comes `frames_done`. The times are in
microseconds, and the words are those of [`luminus get frames`](scripts.md#get).

An error ends the connection. It comes only for a number that has no meaning, so it is always a mistake in the program.

## Buttons that windows go to

Since version 3 of `luminus_desktop_v1` a bar can say where the button of a window is: `set_goal` on its
`luminus_window_v1`, with the surface of the bar and a box in it. [The motions](settings.md#animations) of `minimize` and
`restore` go there and come from there.

1. Say it again when the button moves, and with a width of 0 when it goes. Nothing is to be said when the bar goes.
2. A window takes the button that is seen on its screen, so a bar on each screen says it for its own surface.
3. `landed` comes a little before the motion ends, so that the button can answer. It names the surface.
4. The window itself is hidden at once, and does not wait for any of this. No `landed` comes when nothing moves.

`box` says where a window is on its screen, with its title, such as for a small picture of the workspace. It changes with
each step of the mouse while somebody moves the window.

## Settings of the desktop

`get_abilities` answers with all that can be set and all that can move: a `setting`, `motion`, `option`, `animation` or
`curve` event for each, and then `abilities_done`. They come from the same tables as [the settings](settings.md), so that a
window with switches for all of them needs no list of its own, and a new one is there by itself. A `type` that you do not
know can still be shown as text.

`act` does one line, as `luminus do` does, and answers with `acted`: empty when it was done, and otherwise what is wrong,
for people. `animation minimize` shows a motion without doing anything else. A line that starts a program is refused, also
inside of an `if`, because the desktop knows better which of them it trusts.

## Versions

`luminus_desktop_v1` has version 3, and all others have version 1. Only `luminus_window_v1` has version 2, for whoever has
bound version 3 of `luminus_desktop_v1`. Later versions add to it, and what is there stays as it is. Bind the lower one of
the version that you know and the version that Luminus says.
