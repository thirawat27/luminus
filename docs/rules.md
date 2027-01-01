# Rules for windows

```conf
window firefox            = workspace 2, maximize
window foot title *notes* = size 40%x50%, place 100% 0%, on-top
window title *Private*    = title off
window *                  = center
```

A rule says what happens to a window when it comes. On the left stands which one, and on the right what happens to it.

## Which window

- `window firefox` is every window of this program.
- `window foot title *notes*` is only one with such a title.
- `window title *notes*` is any program with such a title.
- `window *` is every window.
- `window kind dialog` is only a window of this kind. A dialog belongs to another window, or has only one size. The
  other kinds are `x11`, `wayland`, and `splash` and `utility`, which only X11 programs say of a window.
- `window sandbox org.mozilla.*` is a program in a sandbox that calls it so, and `window sandbox org.flatpak` all in
  that of Flatpak. X11 programs do not count, since nobody can tell where they are.
- `window firefox first` is a window of Firefox that comes while it has no other one.

All of these can stand together, with the title at the end: `window * kind x11 first title *Files*`. The name of a
program can have several words, such as `window Some Program first`.

A `*` stands for any letters, and a `?` for one. Capital letters make no difference. To see the names, open the program
and ask:

```sh
luminus get windows
```

What stands behind `"program"` is the name. For an X11 program that is its class.

## What happens

All [actions](keys.md#all-actions) work here. They are done with the new window. Three more are only for rules:

| | |
|---|---|
| `workspace 2` | The window goes there, and you stay where you are. If there is no such workspace yet, it is made |
| `screen HDMI-A-1` | It goes to this screen. `luminus get screens` has the names. If that screen is not there, nothing happens |
| `animation open slide` | It [moves](settings.md#for-one-window-workspace-or-screen) in its own way. `animation off` is without any motion |
| `behind` | It does not get the keyboard, so you can go on typing |

```conf
window thunderbird = workspace 4, behind
window mpv         = screen HDMI-A-1, fullscreen
```

If you want to go along with the window, use the action that takes it there:

```conf
window steam = workspace take 3
```

## Where it was the last time

With `remember = yes` you need no rule for a place that you give a window by hand: a program opens its window again
where it was, as large as it was, and maximized if it was so.

- It counts from the corner of the screen that you use then, and not for a second window of the same program. A rule
  counts more.
- Luminus keeps the names of the programs and these numbers in `~/.local/state/luminus/windows`, which only you can
  read. Remove that file to forget them.

## Good to know

- All rules that fit are used, from the first line to the last. A rule for one program can stand below one for all.
- In a rule `maximize` means `maximize on`, so a window that fills the screen already stays so. The same goes for all
  others with `[on|off]`.
- A rule counts once, when the window comes. If its title changes later, nothing happens.
- A dialog does not go to another workspace. It stays with its window.
- After you save the file, new windows follow the new rules. Those that are there stay as they are.
