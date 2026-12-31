# Installing

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh
```

**This works only once there is a release, and there is none yet.** Until then you have to [build it](building.md). The
script was tried in containers of the four distributions, with files of our own in the place of a release, and never yet
with a release on GitHub or on a real computer.

Without `curl`, as on a new Debian, the same with `wget`:

```sh
wget -qO- https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh
```

A version before the first one, such as 1.0.0-alpha.0, is one to try, and GitHub does not call it the latest. As long as
there is no other, the address has to name it:

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/download/v1.0.0-alpha.0/install.sh | sh
```

## What it does

1. It looks which distribution, which version of it, and which processor you have.
2. It loads `SHA256SUMS` and the one package that fits. If there is none, it says for which systems there are
   packages.
3. It compares the SHA256 sum of the package. If the sum is missing, wrong or there twice, nothing is installed.
4. It installs the package with `apt`, `dnf` or `pacman`, as root through `sudo`, `doas` or `run0`. The question for
   your password is the only one. Only root itself and a `sudo` that asks for none were tried.
5. It starts `luminus example` to see that the program works here, and tells what to do next.

There are packages for these, all for x86_64:

| | |
|---|---|
| Debian | 13 |
| Ubuntu | 26.04 |
| Fedora | 45 |
| Arch | What is there today. Those that say they are like Arch get the same package. Nobody has tried that |

On Arch it brings the whole system up to date first, without asking, as everything there has to fit together.

The sum shows that the package came whole and as it was released. It comes from the same place as the package, so it
does not help against somebody who can change the release itself.

## What it takes

```sh
sh install.sh --version 1.0.0        # this version
sh install.sh --from ~/Downloads     # the files of a release that are there already, or at another address
sh install.sh --remove               # takes Luminus away
sh install.sh --help
```

Without a file, the words stand behind `sh -s --`:

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh -s -- --version 1.0.0
```

A folder for `--from` needs `SHA256SUMS` and the package next to each other.

## What comes along

The packages recommend what the first start needs, so it is there from the beginning, also when you install by hand:

| | |
|---|---|
| `foot` | The terminal of Super+Enter |
| `fuzzel` | The list of all programs, when you tap Super |
| `grim`, `slurp`, `wl-clipboard` | [Pictures of the screen](share.md) |
| `swaylock` | Super+L locks the screen |
| `xdg-desktop-portal` with its parts `gtk` and `wlr`, `wireplumber` | For sharing the screen |
| Xwayland | Programs that only know X11 |
| A theme for the pointer | On Debian and Ubuntu, `adwaita-icon-theme` |

Debian and Ubuntu take no `foot` when you
have another terminal that Luminus knows, and no `fuzzel` when you have `wofi`. On Arch the script looks for them.

You can remove each of them again, and Luminus stays.

## By hand

Load the package for your system and `SHA256SUMS` from [the releases](https://github.com/thirawat27/luminus/releases)
into one folder. Then see whether the package is right:

```sh
sha256sum --check --ignore-missing SHA256SUMS
```

It has to say the name of the package and `OK`. Do not install one of which it says anything else, or nothing.

### Debian and Ubuntu

```sh
sudo apt update
sudo apt install ./luminus_*.deb
```

### Fedora

```sh
sudo dnf install ./luminus-*.rpm
```

Silverblue and others whose `/usr` cannot be changed take a package with `rpm-ostree install`. Nobody has tried that,
and the script refuses to do it.

### Arch

```sh
sudo pacman -Syu
sudo pacman -U ./luminus-*.pkg.tar.zst
sudo pacman -S --needed --asdeps foot fuzzel grim slurp swaylock wireplumber wl-clipboard \
    xdg-desktop-portal xdg-desktop-portal-gtk xdg-desktop-portal-wlr xorg-xwayland \
    adwaita-cursors default-cursors ttf-dejavu
```

The last line is what `pacman` does not do by itself. `foot` does not start without a font, such as `ttf-dejavu`.

## Start it

Log out, choose "Luminus" at the login screen, and log in. The choice is often behind a wheel or in a list, sometimes
only after you have clicked on your name. Without a login screen, log in at a console as yourself and type `luminus`.

[Getting started](start.md) goes on from here.

## Up to date

Use the same line again. It says so when you have a newer version already, and changes nothing. If Luminus runs, leave
it with `luminus do end`, which ends all programs too, and start it again.

`apt`, `dnf` and `pacman` do not do it by themselves, for the packages come from no place that they know.

## Back to an older version

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh -s -- --version 1.0.0
```

Only with `--version` the script goes back. By hand each one has a way of its own:

```sh
sudo apt install --allow-downgrades ./luminus_*.deb
sudo dnf downgrade ./luminus-*.rpm
sudo pacman -U ./luminus-*.pkg.tar.zst
```

An older version may not know a setting that you use. `luminus check` says which one, and all other lines still work.

## Remove it

```sh
curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh -s -- --remove
```

By hand it is one of these:

```sh
sudo apt purge luminus
sudo dnf remove luminus
sudo pacman -R luminus
```

`dnf` also takes away what came along and nothing else needs. With the others `foot`, `fuzzel` and the rest stay.
`sudo apt autoremove` finds those that nothing else needs.

Your settings stay as well. To delete them, too:

```sh
rm -r ~/.config/luminus
```

One that you have built yourself goes away [in another way](building.md#install).

## When it does not work

- **`curl: (22) The requested URL returned error: 404`**: there is no release, or only one to try. See the beginning of
  this page.
- **"There is no package for ..."**: [build it](building.md).
- **`sudo` does not let you do this**: on a Debian with a password for root nobody else has `sudo`. Type `su -`, and use
  the same line there.
- **`pacman` cannot check a signature**: `sudo pacman -Sy archlinux-keyring && sudo pacman -Su`, and then again.
