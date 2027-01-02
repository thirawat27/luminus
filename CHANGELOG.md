# What has changed

```sh
grep -m 1 version: meson.build     # which one you have in this folder
```

The numbers follow [Semantic Versioning](https://semver.org).

## 1.3.1

- No picture is lost any more when it is sent right after the one before while the cursor is hidden. The screen then
  showed the old one until something changed again.
- wlroots has one more patch: `wlroots-0.20-pictures-sent-too-early.patch`. Whoever builds it has to take it too.

## 1.3.0

- Windows, dialogs, workspaces, menus and bars can move as you like: `animation open = pop, 180 ms, curve soft`. There is
  such a line for each [event](docs/settings.md#animations), also for one window, workspace or screen alone.
- These motions are there: `fade`, `pop`, `slide`, `glide`, `shrink` and `rise`.
- `curve` and `motion` add curves and motions of your own.
- Windows are seen to open, close, go away and come back, and another workspace slides in. `animations = no` ends all
  of it as before.
- `animations` also takes `auto`, which is the usual now: nothing moves while the graphics card is too slow for it.
- `luminus get animations` tells what is seen for each event, and all motions, options and curves.
  `luminus do animation minimize` shows one without doing anything.
- A bar says where the button of a window is with `set_goal`, and the window goes there. `luminus_desktop_v1` has version 3
  for this: it also does one line with `act`, tells all that can be set with `get_abilities`, and where windows are. See
  [Buttons that windows go to](docs/protocol.md#buttons-that-windows-go-to).

## 1.2.0

- `screen DP-1 = hdr on` shows HDR on a screen that can do it, with blur, shadows and round corners as before. It was
  tried in a virtual machine, but on no real screen yet, and is off until you ask for it.
- `screen DP-1 = profile ~/screen.icc` makes the colors of a measured screen right.
- Programs can say what their colors mean (`wp_color_manager_v1`), also for a screen without HDR.
- The light for the night is drawn where the card cannot make it, such as in virtual computers.
- `luminus get screens` has `hdr` and `profile`, and `luminus get frames` may say `colors` in `why`.
- SceneFX has one more patch: `scenefx-0.5-what-colors-mean.patch`. Whoever builds it has to take it too.

## 1.1.0

- A new window lies beside the bars and not below them, also a dialog and one that is larger than the room there.
- Programs hear how large a window can be beside the bars, without its title, and hear it again when that changes.
- `luminus get frames` tells how long each picture of a screen takes, whether a window that fills the screen goes there
  directly, and what is in the way if not. A desktop asks for the same with `get_frames` of `luminus_desktop_v1`, which has
  version 2 now.
- `blur = auto` gives blur up while the graphics card is too slow for it, and tries it again later. Programs hear of it
  in `capabilities` of `ext-background-effect`. This is the usual now, and `blur = yes` is as it was before.
- `mouse curve` and three more like it say how fast the pointer or the view goes for each speed of the hand, and
  `mouse angle` is for a mouse that lies turned in it.
- `hint color` is the color of the area where a window would go.
- Lines with `mouse` can have `always` at the end, and then count while a program has all keys.
- `--socket` and `--title` name the display and the window in which Luminus runs on another desktop, and `--version` says
  which one it is.
- A bar or a launcher that has the keyboard can hold the pointer, such as a program that gives the mouse to another
  computer.
- The choice with Alt+Tab does not end any more when an input method says something of its own keyboard.

## 1.0.0

The first one.

- A file of settings with one line for each thing. It counts when it is saved, and `luminus check` says what is wrong.
- `include` for settings in several files, and `/etc/xdg/luminus/luminus.conf` for everybody at a computer.
- Keys, rules for windows and scripts use the same names for what they do.
- `luminus do`, `luminus get` and `luminus watch` for scripts.
- Windows in halves and quarters, and four ways in which they arrange themselves.
- Buttons of a mouse, swipes, pinches, corners and the edges of a touchscreen do the same things as keys.
- Titles with the buttons, colors and lines that you want, and edges that hold a window which the mouse moves.
- The mouse on titles, on borders and beside all windows, and parts of the screen with a name that windows can fill.
- Alt+Tab shows the chosen window, and one line switches off all that moves by itself.
- Tabs of windows of any program, windows that are put aside, and windows of which only the title is seen.
- Lines for each screen, with its size, rate, scale, place, and room at its edges that windows leave free.
- Games that fill the screen can show each picture at once (`tearing`), and the screen adapts to them only.
- Windows that open where they were the last time, if you want that (`remember`).
- Workspaces with names (`workspace 2 = Mail`), which end or begin again, and which all screens can change together.
- Workspaces for each screen, and a stage for a screen that others look at.
- Blur, shadows and round corners. `luminus-plain` for computers without 3D has the round corners only.
- Programs can lock the screens, hear when nobody is there, and switch the screens off. Lines with `away` do it without
  another program.
- Pictures of the screen, sharing it with the desktop portal, input methods and keyboards on the screen, for programs
  that the settings name. The setting `trust` and `start trusted` say which ones.
- Lines with `end` for what has to happen before Luminus ends. D-Bus and systemd hear when it begins and ends.
- After the graphics card was reset, Luminus makes everything anew and goes on.
- Light for the night.
- A magnifier, for the whole screen or as a lens, screens that only programs see, and actions that ask what a window is
  like: `if` and `each`.
- Titles with the name of the window in any language, or those of another program, with the protocol `luminus-shell`.
- Menus for windows, for programs and to leave, with menus in them, and a list of all windows that Alt+Tab shows as well.
  Luminus draws them itself, or a program such as `fuzzel` does.
- Whoever builds Luminus needs Pango and Cairo.
- Games can hold the pointer.
- Keys that work while the screens are locked, that act when they go up, or that count by their place on the keyboard.
- Lines with `device` for one mouse, touchpad, touchscreen or tablet, and more choices for all of them.
- Sticky keys, slow keys, bounce keys, mouse keys, and a pointer that clicks when it rests.
- Drawing tablets, with the pressure of the pen for programs that know of it. Everywhere else the pen is a mouse.
- Programs with another computer in them can have all keys, and Super+Escape takes them back.
- Programs for X11, through Xwayland, which can also stay (`x11`), and commands that run with it (`start x11`).
- One line that installs it on Debian, Ubuntu, Fedora and Arch, brings it up to date, and takes it away again. A
  terminal and a launcher come along.

### For desktops that build on Luminus

These have changed since the first code. Only names of files are others, and nothing else that was there has gone:

- The files of the protocols are now `protocol/luminus-shell.xml` and `protocol/luminus-trial.xml`, without `-v1` at the
  end. What is in them is the same, also the names of the interfaces, such as `luminus_desktop_v1`. So programs that are
  already built go on working, and only what copies or names these files has to follow.
- A program that is trusted through the socket of `--trusted` now also gets `wlr-screencopy`, `ext-image-copy-capture`,
  `virtual-keyboard`, `wlr-virtual-pointer`, `input-method` and `wlr-gamma-control`. No other program sees these.
- Programs that come through `security-context` get only what a usual window needs.
- Every program can now hold the pointer, use drawing tablets, and ask for all keys. Super+Escape takes the keys back.
- `menu desktop`, `menu windows` and `menu end` come to the desktop as `ask`, in place of the menus that Luminus shows
  without one. `get list` and `get menu` are new.
- `-Dsession=false` also leaves out the files for the desktop portal and the menus.
- A window goes on drawing while a program has its picture, also when it is put away or its screen has no rate. Before,
  it could stand still until that program asked for the next picture. And a picture that was asked for while the window
  stood still now comes when it changes.
- Whoever begins to take pictures with `ext-image-copy-capture` gets some without a change in the first 3 seconds.
- While the screens are locked, no program gets a new picture of a window, also a trusted one.
- Whether a program is trusted is decided once, when it connects.
- `package/patches` has new patches for wlroots. Without them any program with a window can end Luminus or hold it up. A
  program that puts more than 64 menus or parts of a window into each other is thrown out.
- A program that asks for the menu of its window again and again gets one list at a time.
- `wlr-output-management` refuses a size of less than 64x64 for a screen that is not one of its own.
- `package/libraries.sh` and `meson.build` build everything with guards against mistakes in memory, and
  `package/hard.sh` refuses a package without them. All libraries are built anew once.
- Titles and names of programs in the lists of windows have at most 512 bytes. A bar that would leave less than 100
  points of a screen to windows is shown, but keeps no place.
- `SIGHUP` reads the settings again. Before, it ended Luminus. Without a file of settings nothing happens.
- `wp_tearing_control_manager_v1` is new for all programs, once the setting `tearing` is `fullscreen`. Each screen in
  `luminus get screens` has `adaptive` and `tearing`.
- `xdg_wm_dialog_v1`, `xdg_system_bell_v1` and `xdg_toplevel_tag_manager_v1` are new for all programs. Whoever uses a
  window gets its dialog instead while that has to be answered first (modal). A window that rings calls.
- With the new setting `middle paste = no`, no program sees `zwp_primary_selection_device_manager_v1`.
- With a file of settings, `ext-workspace-v1` tells the names of workspaces that have one there, and not their numbers.
- Windows for X11 can ask to be in front of the others, behind them, or on all workspaces, and hear when they are.
- `luminus_trial_v1`, which only `--trust-all` offers, has version 3 with `lose_card` and `key`.
- Building it needs libinput 1.28 or newer. In `package/libraries` only the words at the top are new.
- Without other settings, a click with the right button beside all windows asks for `menu desktop`, windows glide to
  their place, and Alt+Tab shows the chosen window when no program of a desktop is there.
- Where the graphics card can do it, `wp_linux_drm_syncobj_manager_v1` is new for all programs, `wp_drm_lease_device_v1`
  for all outside a sandbox, and `zwlr_export_dmabuf_manager_v1` for trusted ones. Glasses for games are no screen now.

What it cannot do yet, and what nobody has tried, is in [Problems](docs/problems.md#what-does-not-work-yet).
