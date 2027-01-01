# Screenshots, sharing, and who may see the screen

```conf
key print                = picture
key shift+print          = picture area
start trusted            = fcitx5
key super+shift+k        = run trusted wvkbd-mobintl
```

The first two are there without being written down.

## Screenshots

**Print** keeps a picture of the screen in the folder `Pictures`. With **Shift+Print** you choose a part of it with the
mouse. The picture is also in the clipboard, if `wl-copy` is there. This needs `grim`, and `slurp` for a part.

While the screens sleep there is no picture. A newer `grim` waits until they wake, and an older one says that it cannot.

If you like another program for it, a key can start that one instead:

```conf
key print = run trusted flameshot gui
```

## Share a screen

A browser or a program for calls asks the desktop portal, and Luminus starts the part of it that knows the screens,
`xdg-desktop-portal-wlr`. A list of the screens comes up, and only the one that you choose is seen. If you press Escape,
or nothing is installed that can show such a list, nothing is shared.

This needs `xdg-desktop-portal`, `xdg-desktop-portal-wlr`, `pipewire` with `wireplumber`, and one of `fuzzel`, `wofi`,
`rofi`, `wmenu` or `bemenu` for the list. If you never want it:

```conf
sharing = no
```

> [!IMPORTANT]
> The question holds programs in a sandbox. Any other one of yours can also ask `xdg-desktop-portal-wlr` itself, which
> then gives it a picture of the whole screen and does not ask you. If you do not want that either, write
> `sharing = no`.

With `xdg-desktop-portal-wlr` 0.8 or newer the list also has the windows. Then only that window is seen, wherever it is.
Ubuntu 26.04, Fedora 45 and Arch have it. Debian 13 has an older one, with screens only.

Own settings of `xdg-desktop-portal-wlr` in `~/.config/xdg-desktop-portal-wlr/config` count as they always do. Without
`chooser_type` in them it may share the first screen without a question, so say there how it asks.
Without `max_fps` a window alone is shared without a picture.

While the screens are locked, the others see the lock. A window that you share by itself stands still until you unlock.

With [a stage](screens.md) others see one screen, and you can hold its picture while you look for something.

## Who may see the screen

A program can see the screen, type for you, or hear every key only if you have named it:

| Line | What it does |
|---|---|
| `start trusted = fcitx5` | This program begins together with Luminus, and may do all of that |
| `key super+shift+k = run trusted wvkbd-mobintl` | The same, when you press the key |
| `trust = all` | Every program may do it, unless it is in a sandbox such as Flatpak |

All others do not even hear that this is possible. What a trusted program starts may do the same, until it goes its own
way in the background. So start it without the option for that: `fcitx5` and not `fcitx5 -d`.

Scripts cannot use `picture` and `run trusted`, because every program of yours can run a script. With `trust = all` they
can.

> [!IMPORTANT]
> This stops a program that only looks around. A bad program of yours that is not in a sandbox can still write to your
> files, also to the settings of Luminus. For programs that you do not know use a sandbox, such as Flatpak. Those get
> none of this, whatever the settings say, and also cannot lock the screens, read the clipboard behind your back, or see
> which windows there are.

Choose `trust = all` if you use many tools of this kind, such as `wtype`, `wl-mirror` or `wf-recorder`, and start them
in a terminal. It is how most window managers for Wayland work.

## Write Chinese, Japanese and more

```conf
start trusted = fcitx5
```

`ibus` can do it as well. Programs for Wayland find it by themselves. Those for X11 need these lines too:

```conf
environment XMODIFIERS    = @im=fcitx
environment GTK_IM_MODULE =
```

The keys of Luminus go on to work while you write. While the screens are locked such a program hears nothing.

For Thai and all other languages that need no list of words, [a layout](settings.md#keyboards) is enough.

## A keyboard on the screen

```conf
start trusted = wvkbd-mobintl --hidden
touch bottom  = run pkill -RTMIN wvkbd-mobintl
```

A finger that comes from the bottom edge shows it, or takes it away.

## Light for the night

```conf
start = wlsunset -l 13.7 -L 100.5
```

This is for Bangkok. `gammastep` works in the same way. No trust is needed for it. Where the card
cannot do it, as in many virtual computers, Luminus draws it. Only `luminus-plain` cannot do that.
