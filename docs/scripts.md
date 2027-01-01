# Scripts

```sh
luminus do workspace next, maximize   # do something
luminus get windows                   # ask for something
luminus watch                         # hear what changes
```

This works in every program that runs in Luminus, such as a terminal.

## Do

`luminus do` takes the same [actions](keys.md#all-actions) as a key:

```sh
luminus do use firefox else run firefox
luminus do size 50%x100%, place 0 0
luminus do "run foot -e sh -c 'date; read x'"
```

Put quotes around it when there is something in it that your shell would change, such as `*` or `;`.

It says nothing when it was understood, and ends with 0. Otherwise it says what is wrong, and ends with 1:

```text
$ luminus do maximise
Nothing is called "maximise". Perhaps it is "maximize"
```

`windows next` is for a key that is held with Alt. In a script, use `use` with the name of a program or the `id` of a
window.

A script cannot use `picture` and `run trusted`, because these see the screen, and every program of yours can run a
script. [Who may see the screen](share.md#who-may-see-the-screen) tells how to change that.

## Get

`luminus get windows` answers with one line. Here it is with room between the parts:

```json
[
  {
    "id": "9af5b5b7db2aff8ade3c084d7a5022eb",
    "program": "firefox",
    "title": "A page",
    "screen": "HEADLESS-1",
    "workspace": 1,
    "x": 440, "y": 228, "width": 400, "height": 300,
    "active": true,
    "seen": true,
    "hidden": false,
    "maximized": false,
    "fullscreen": false,
    "on-top": false,
    "everywhere": false,
    "aside": false,
    "rolled": false,
    "arranged": false,
    "calls": false,
    "dialog": false,
    "tabs": 0
  }
]
```

| | |
|---|---|
| `id` | Says which window it is, as long as it is there. `luminus do use` takes it as well |
| `program`, `title` | What a [rule](rules.md) compares |
| `tag` | Which of the windows of its program it is, if the program says so |
| `screen`, `workspace` | Where it is. Both are missing while there is no screen |
| `x`, `y`, `width`, `height` | In points, without the title, across all screens |
| `active` | It has the keyboard |
| `seen` | It is on a workspace that a screen shows, and was not put away. Another window may still cover it |
| `hidden` | It was put away |
| `aside`, `rolled` | It was put aside, or only its title is seen |
| `arranged` | It has its place from the workspace, not from you |
| `calls` | It wants somebody to look at it |
| `dialog` | It belongs to another window |
| `tabs` | How many windows share its place, or 0 |

The window that was used last comes first.

`luminus get screens` tells of the screens and their workspaces:

```json
[
  {
    "name": "HEADLESS-1",
    "description": "Headless output 1",
    "x": 0, "y": 0, "width": 1280, "height": 720,
    "scale": 1,
    "active": true,
    "stage": false,
    "adaptive": false,
    "tearing": false,
    "hdr": false,
    "profile": false,
    "workspaces": [
      {"number": 1, "name": "Mail", "shown": true, "windows": 2, "arranged": "free"},
      {"number": 2, "shown": false, "windows": 0, "arranged": "free"}
    ]
  }
]
```

`name` is only there for a workspace that has one. `active` is the screen that was used last. `adaptive` and `tearing`
are [for games](screens.md#games), `hdr` and `profile` are [for colors](screens.md#hdr-and-colors). `arranged` is one of `free`, `halves`, `main`, `row` and `one`.

`luminus get devices` tells what there is to point with, for [lines with `device`](settings.md#one-device). The kind is
`mouse`, `touchpad`, `touchscreen` or `tablet`, and the screen is there for those that belong to one:

```json
[{"name": "ELAN Touchscreen", "kind": "touchscreen", "screen": "eDP-1"}]
```

`luminus get animations` tells all about [animations](settings.md#animations): what is seen for each event now, in the
words of the settings, and every motion, option and curve that can stand there. A program that lets somebody choose them
needs no list of its own. `on` is false while nothing moves, which is also so while `auto` lets a slow card rest.

```json
{"on": true, "speed": 100,
 "events": [{"event": "open", "shows": "pop, 160 ms, curve soft, from 94%", "motion": "pop", "time": 160, "curve": "soft",
   "usual": "pop, 160 ms, curve soft, from 94%", "help": "A window opens", "can": ["off", "fade", "pop"]}],
 "motions": [{"motion": "pop", "help": "It grows", "options": [{"option": "from", "type": "percent", "least": 0,
   "most": 200, "usual": "94%", "help": "How large it is at first"}]}],
 "curves": [{"curve": "calm", "is": "0.2 0.8 0.2 1", "help": "Fast first"}]}
```

`luminus do animation minimize` shows one of them on the window that is used, which stays where it is.

`luminus get frames` tells how long each screen needs to draw a picture, and whether a window that fills the screen goes
to it directly. Ask as often as you like: it changes nothing, and `luminus watch` does not tell it.

```json
[{"name": "DP-1", "drawn": 5120, "room": 6.944, "last": 1.204, "mean": 1.187, "longest": 3.018, "late": 0,
  "blur": true, "direct": false, "why": "front"}]
```

| | |
|---|---|
| `drawn` | How many pictures there were since the screen came. A screen on which nothing changes has no new ones |
| `room` | The milliseconds from one picture to the next, as fast as the screen is |
| `last`, `mean`, `longest` | The milliseconds that a picture took, for the last 120 of them. The work of the graphics card counts as well when its driver can tell it |
| `late` | How many of these 120 took longer than `room` |
| `blur` | Whether there is [blur](settings.md#blur) now |
| `direct` | The last picture was that of the window itself. Nothing was drawn, which is the fastest way for a game |
| `why` | What is in the way. It is missing when `direct` is `true` |

| `why` | |
|---|---|
| `window` | No window fills the screen with `fullscreen` |
| `front` | Something is in front of it, such as a notice or a menu |
| `parts` | The window has several pictures, such as a video with a menu of its own |
| `small` | Its picture does not fill the screen |
| `clear` | It does not say that nobody can look through it |
| `turned` | The screen is turned, and the picture is not |
| `pointer` | The pointer is drawn, for the card does not show it |
| `zoom` | [Something is seen larger](screens.md#see-it-larger) |
| `pictures` | A program takes pictures of the screen, or shows it to others |
| `light` | The light for the night is drawn, for the card cannot do that |
| `colors` | The screen has HDR or a profile, so the colors of the picture have to be changed |
| `card` | None of these. The card or its driver refuses this kind of picture |

With `jq` you take out what you need:

```sh
luminus get windows | jq -r '.[] | select(.active) | .title'
```

For a script in the shell there are two that need no JSON. Each line has columns with a tab between them:

- `luminus get list` tells the id, the program and the title of each window.
- `luminus get menu` tells the name and the actions of each line that the settings add to [the menu](keys.md#menus).

## Watch

`luminus watch` first tells how everything is, and then writes a line for each thing that changes. It ends when Luminus
does.

| Line | When |
|---|---|
| `{"event":"screens","screens":[…]}` | A screen or a workspace has changed. It is the same as `luminus get screens` |
| `{"event":"window","window":{…}}` | A window is new, or something about it has changed. It is the same as in `luminus get windows` |
| `{"event":"gone","id":"…"}` | A window has closed |
| `{"event":"settings"}` | The settings were read again |

More of these may come, and more names in each of them. Leave out what you do not know.

## A whole script

[status.py](../examples/status.py) needs nothing but Python. It writes a line for a bar whenever something changes:

```sh
python3 examples/status.py
```

```text
[1] · · ·  A page
1 [2] · ·  notes
```

A script can start together with Luminus. For this one, copy it to that folder first:

```conf
start = python3 ~/.config/luminus/status.py > /tmp/status
```

## Without the command

The command talks to a socket, `$LUMINUS_SOCKET`. Write one line, such as `get windows`, and read until the end:

- `get` answers with a line of JSON. `get list` and `get menu` answer with `done` and then their lines.
- `do` answers with `done`.
- `watch` goes on with one line for each thing.
- If something is wrong, the answer is `wrong` and the reason.

```python
import json, os, socket

with socket.socket(socket.AF_UNIX) as luminus:
    luminus.connect(os.environ["LUMINUS_SOCKET"])
    luminus.sendall(b"get windows\n")
    print(json.loads(luminus.makefile().read()))
```

Only programs of the same person can use it. A question has at most 4095 letters, and 64 programs can ask at the same
time. There is no such socket when a desktop has started Luminus with `--trusted`.
