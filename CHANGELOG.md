# What has changed

```sh
grep -m 1 version: meson.build     # which one you have in this folder
```

The numbers follow [Semantic Versioning](https://semver.org).

## 1.0.0-alpha.0

Not released yet. This is the first one, for people who want to try it and tell how it went.

- A file of settings with one line for each thing. It counts when it is saved, and `luminus check` says what is wrong.
- Keys, rules for windows and scripts use the same names for what they do.
- `luminus do`, `luminus get` and `luminus watch` for scripts.
- Windows in halves and quarters, and four ways in which they arrange themselves.
- Buttons of a mouse, swipes, pinches, corners and the edges of a touchscreen do the same things as keys.
- Tabs of windows of any program, windows that are put aside, and windows of which only the title is seen.
- Lines for each screen, with its size, rate, scale and place.
- Workspaces for each screen, and a stage for a screen that others look at.
- Blur, shadows and round corners. `luminus-plain` for computers without 3D has the round corners only.
- Programs can lock the screens, hear when nobody is there, and switch the screens off. Lines with `away` do it without
  another program.
- Pictures of the screen, sharing it with the desktop portal, input methods and keyboards on the screen, for programs that
  the settings name. The setting `trust` and `start trusted` say which ones.
- Light for the night.
- A magnifier, screens that only programs see, and actions that ask what a window is like: `if` and `each`.
- Plain titles, or those of another program, with the protocol `luminus-shell-v1`.
- Programs for X11, through Xwayland.
- Menus for windows, for programs and to leave, and a list of all windows, shown by a program such as `fuzzel`.
- Games can hold the pointer.
- Drawing tablets, with the pressure of the pen for programs that know of it. Everywhere else the pen is a mouse.
- Programs with another computer in them can have all keys, and Super+Escape takes them back.
- One line that installs it on Debian, Ubuntu, Fedora and Arch, brings it up to date, and takes it away again. A
  terminal and a launcher come along.

### For desktops that build on Luminus

These have changed since the first code. Nothing that was there has gone:

- A program that is trusted through the socket of `--trusted` now also gets `wlr-screencopy`, `ext-image-copy-capture`,
  `virtual-keyboard`, `wlr-virtual-pointer`, `input-method` and `wlr-gamma-control`. No other program sees these.
- Programs that come through `security-context` get only what a usual window needs.
- Every program can now hold the pointer, use drawing tablets, and ask for all keys. Super+Escape takes the keys back.
- `menu desktop`, `menu windows` and `menu end` come to the desktop as `ask`, in place of the menus that Luminus shows
  without one. `get list` and `get menu` are new.
- `-Dsession=false` also leaves out the files for the desktop portal and the menus.

What it cannot do yet, and what nobody has tried, is in [Problems](docs/problems.md#what-does-not-work-yet).
