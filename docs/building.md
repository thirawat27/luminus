# Building

```sh
sudo sh package/system.sh install build
sudo sh package/libraries.sh
export PKG_CONFIG_PATH=/usr/lib/luminus/lib/pkgconfig:/usr/lib/luminus/share/pkgconfig
meson setup build --prefix=/usr -Dc_link_args=-Wl,-rpath,/usr/lib/luminus/lib
ninja -C build
```

The first line installs what your distribution has, on Debian, Ubuntu, Fedora and Arch. On Arch it also brings the whole
system up to date, as everything there has to fit together. The second one builds the libraries that your distribution
does not have, or not in the version that is needed. They go to `/usr/lib/luminus`, where nothing else on your computer
uses them.

Once there is a release you do not have to build anything: [installing](install.md) is one line.

## What it needs

- A compiler for C11, Meson 1.3 or newer, and Ninja
- wlroots 0.20.3, with the patches in `package/patches`
- SceneFX 0.5, with its patches
- Wayland 1.24 and wayland-protocols 1.47 or newer
- xkbcommon, libinput, pixman, EGL, GBM and OpenGL ES
- Pango and Cairo, for the letters of titles and menus, and at least one font
- Xwayland, if you use programs for X11

wlroots of your distribution is not enough: without the patches the round corners of `luminus-plain` cannot be built.

## Try it

You do not have to install it. In another Wayland desktop this opens a window:

```sh
./build/luminus
```

Without any screen at all, for a script or a test:

```sh
WLR_BACKENDS=headless ./build/luminus-plain
```

## Install

```sh
sudo meson install -C build
```

[install.sh](install.md) does not write over it, so take it away before you go on with a package. A terminal and a
launcher do not come along: [these programs](install.md#what-comes-along) are good to have.

This puts these files on your computer:

| | |
|---|---|
| `/usr/bin/luminus` | It draws with a graphics card, with blur, shadows and round corners |
| `/usr/bin/luminus-plain` | It needs none, and has no blur and no shadows. `luminus` goes on with it when it has to |
| `/usr/share/wayland-sessions/luminus.desktop` | The session at the login screen |
| `/usr/lib/systemd/user/luminus-session.target` | With it systemd knows when that session begins and ends |
| `/usr/share/man` | `man luminus` and `man luminus.conf` |
| `/usr/share/doc/luminus` | These pages and the examples |

To take it away again:

```sh
sudo ninja -C build uninstall
sudo rm -r /usr/lib/luminus            # the libraries of the second line
```

## For a desktop of its own

```sh
meson setup build -Dsession=false
```

Then there is no session, and no pages. Both programs go to `libexec/plumora`, where only the desktop looks for them.

## Test it

```sh
meson test -C build
```

[Tests](tests.md) has more about it.
