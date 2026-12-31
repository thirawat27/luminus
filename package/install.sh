#!/bin/sh
# Installs Luminus on Debian, Ubuntu, Fedora and Arch, brings it up to date, or takes it away. It works alone:
#   curl -fsSL https://github.com/thirawat27/luminus/releases/latest/download/install.sh | sh
# `help` below has the options, and docs/install.md the details. Everything is a function that only the last line calls,
# so a file that was loaded in part does nothing. What it starts gets no input, for that may be this file itself.

releases=https://github.com/thirawat27/luminus/releases
newest="https://api.github.com/repos/thirawat27/luminus/releases?per_page=1"
pages=https://github.com/thirawat27/luminus/blob/main/docs

help() {
    cat << 'END'
Installs Luminus from its releases, or brings it up to date: install.sh [option]...
  --version X   this version, such as 1.0.0, also when a newer one is installed
  --from X      take the package and SHA256SUMS from this folder or address, and not from GitHub
  --remove      take Luminus away again. Your settings stay
  --help        this text
Without a file:  curl -fsSL <address of install.sh> | sh -s -- <option>...
END
}

say() { printf '%s\n' "$*"; }
fail() { printf 'Luminus: %s\n' "$*" >&2; exit 1; }
have() { command -v "$1" > /dev/null 2>&1; }

# Says in `kind` how this system keeps its packages, and in `system` and `architecture` what it is.
look_at_system() {
    [ -r /etc/os-release ] || fail "This system does not say what it is: there is no /etc/os-release."
    # Only these words of it, for it may set any variable.
    ID=$(. /etc/os-release && printf %s "${ID:-}")
    VERSION_ID=$(. /etc/os-release && printf %s "${VERSION_ID:-}")
    like=$(. /etc/os-release && printf %s "${ID_LIKE:-}")
    system=$(. /etc/os-release && printf %s "${PRETTY_NAME:-${ID:-unknown}}")
    architecture=$(uname -m)
    kind=
    case $ID in
    debian | ubuntu) kind=debian architecture=$(dpkg --print-architecture) ;;
    fedora) kind=fedora ;;
    arch) kind=arch ;;
    *) case " $like " in *" arch "*) kind=arch ;; esac ;;
    esac
    [ ! -e /run/ostree-booted ] || fail "$system has a /usr that no package manager may change." \
        "Install the package by hand: $pages/install.md#fedora"
}

# Finds in `root` what makes one root.
look_for_root() {
    root=
    [ "$(id -u)" != 0 ] || return 0
    for root in sudo doas run0; do
        ! have $root || return 0
    done
    fail "Only root may do this, and there is no sudo, doas or run0. Become root with \"su -\", and do the same again."
}

# as_root <what is done> <code for sh> [word]...: one call, so that there is one question for the password.
as_root() {
    doing=$1
    shift
    # `root` is one word or none.
    # shellcheck disable=SC2086
    $root sh -c "$@" < /dev/null || {
        [ -z "$root" ] || say "If $root does not let you do this: become root with \"su -\", and do the same again." >&2
        fail "$doing did not work. What went wrong stands above."
    }
}

# Says in `installed` which version is there, or nothing.
look_for_luminus() {
    installed=
    case $kind in
    debian) case $(dpkg-query --show --showformat '${Status}' luminus 2> /dev/null) in
        *" installed") installed=$(dpkg-query --show --showformat '${Version}' luminus) ;;
        esac ;;
    fedora) ! rpm --query luminus > /dev/null 2>&1 ||
        installed=$(rpm --query --queryformat '%{VERSION}-%{RELEASE}' luminus) ;;
    arch) ! pacman --query luminus > /dev/null 2>&1 || installed=$(pacman --query luminus | cut -d ' ' -f 2) ;;
    esac
}

remove() {
    [ -n "$kind" ] || fail "There are no packages of Luminus for $system, so there is none to remove."
    look_for_luminus
    if [ -z "$installed" ]; then
        say "The package of Luminus is not installed, so there is nothing to remove."
        [ ! -e /usr/bin/luminus ] || say "You have built the one in /usr/bin yourself: $pages/building.md#install"
        return 0
    fi
    look_for_root
    say "Removing Luminus $installed${root:+, with $root}"
    case $kind in
    debian) as_root "Removing Luminus" 'DEBIAN_FRONTEND=noninteractive \
        apt-get --quiet --yes -o DPkg::Lock::Timeout=120 purge luminus' ;;
    fedora) as_root "Removing Luminus" 'dnf remove --assumeyes luminus' ;;
    arch) as_root "Removing Luminus" 'pacman --remove --noconfirm luminus' ;;
    esac
    look_for_luminus
    [ -z "$installed" ] || fail "Luminus $installed is still there."
    say ""
    say "Luminus is removed."
    say "Your settings stay in ~/.config/luminus. Delete that folder if you do not want them any more."
    [ $kind = fedora ] || say "Programs that came along, such as foot and fuzzel, stay as well."
}

# fetch <folder or address> <name> <file>: 1 means that it is not there, 2 that something else went wrong.
fetch() {
    case $1 in
    http://* | https://*)
        only='=https'
        case $1 in http://*) only='=http,https' ;; esac
        code=0
        if have curl; then
            curl --fail --silent --show-error --location --proto "$only" --proto-redir "$only" --retry 3 \
                --connect-timeout 30 --speed-limit 1 --speed-time 60 --output "$3" "$1$2" \
                < /dev/null 2> "$work/said" || code=$?
            [ $code != 22 ] || return 1
        elif have wget; then
            # wget follows an address with https to one without. That one goes to a place where nobody answers.
            way=${http_proxy:-}
            [ $only != '=https' ] || way=http://127.0.0.1:9
            http_proxy=$way wget --no-verbose --tries=3 --timeout=60 --output-document="$3" "$1$2" \
                < /dev/null 2> "$work/said" || code=$?
            [ $code != 8 ] || return 1
        else
            fail "Neither curl nor wget is installed, so nothing can be loaded."
        fi
        [ $code = 0 ] || { cat "$work/said" >&2; return 2; } ;;
    *)
        [ -e "$1$2" ] || return 1
        cp "$1$2" "$3" || return 2 ;;
    esac
}

# Finds the place with the files, in `place`, and loads the list of the sums.
find_release() {
    code=0
    if [ -n "$from" ]; then
        case $from in
        http://* | https://*) place=${from%/}/ ;;
        *) [ -d "$from" ] || fail "There is no folder $from."
            place=$(cd "$from" && pwd)/ ;;
        esac
    elif [ -n "$version" ]; then
        place=$releases/download/v$version/
    else
        place=$releases/latest/download/
    fi
    say "Looking for Luminus in ${place%/}"
    fetch "$place" SHA256SUMS "$work/SHA256SUMS" || code=$?
    if [ $code = 1 ] && [ -z "$from$version" ]; then
        # GitHub does not call a version before the first one, such as 1.0.0-alpha.0, the latest.
        code=0
        fetch "$newest" "" "$work/newest" || code=$?
        [ $code != 2 ] || fail "GitHub could not be asked which releases there are. Nothing is installed."
        [ $code = 1 ] || version=$(sed -n 's/.*"tag_name": *"v\([0-9A-Za-z.+-]*\)".*/\1/p' "$work/newest" | head -n 1)
        [ -n "$version" ] || fail "There is no release of Luminus yet. You can build it: $pages/building.md"
        place=$releases/download/v$version/
        say "The newest one is $version, a version to try, in ${place%/}"
        code=0
        fetch "$place" SHA256SUMS "$work/SHA256SUMS" || code=$?
    fi
    [ $code != 1 ] || fail "There is no SHA256SUMS in ${place%/}. Without it nobody knows if a package is right," \
        "so nothing is installed.${version:+ Is there a version $version? See $releases}"
    [ $code = 0 ] || fail "${place%/} could not be loaded. Nothing is installed."
}

# For which systems there are packages, from the names of package/make.sh.
list_systems() {
    awk '{ print $2 }' "$work/SHA256SUMS" | sed -n \
        -e 's/^.*-debian\([0-9.]*\)_\([a-z0-9]*\)\.deb$/  Debian \1 (\2)/p' \
        -e 's/^.*-ubuntu\([0-9.]*\)_\([a-z0-9]*\)\.deb$/  Ubuntu \1 (\2)/p' \
        -e 's/^.*\.fc\([0-9]*\)\.\([a-z0-9_]*\)\.rpm$/  Fedora \1 (\2)/p' \
        -e 's/^.*-\([a-z0-9_]*\)\.pkg\.tar\.zst$/  Arch (\1)/p' | sort -u
}

# Finds the one package for this system in the list, as `package` and `sum`.
find_package() {
    # 1.0.0-alpha.0 is 1.0.0~alpha.0 for Fedora, of which GitHub makes 1.0.0.alpha.0, and 1.0.0alpha.0 for Arch.
    case $kind in
    fedora) number=$(printf %s "$version" | sed 's/-/./') ;;
    arch) number=$(printf %s "$version" | tr -d -) ;;
    *) number=$version ;;
    esac
    number=${number:-[0-9]*}
    case $kind in
    debian) pattern="luminus_$number-$ID${VERSION_ID}_$architecture.deb" ;;
    fedora) pattern="luminus-$number-[0-9]*.fc$VERSION_ID.$architecture.rpm" ;;
    arch) pattern="luminus-$number-[0-9]*-$architecture.pkg.tar.zst" ;;
    *) pattern= ;;
    esac
    package= sum= other=
    while read -r a_sum a_name; do
        a_name=${a_name#\*}
        # The pattern has to be one here.
        # shellcheck disable=SC2254
        case $(printf %s "$a_name" | tr '~' .) in
        $pattern) ;;
        *) continue ;;
        esac
        [ "$a_name" != "$package" ] || fail "SHA256SUMS has $package twice, so nobody knows which sum is right." \
            "Nothing is installed."
        [ -z "$package" ] || other=$a_name
        package=$a_name sum=$a_sum
    done < "$work/SHA256SUMS"
    if [ -z "$package" ]; then
        say "There is no package${version:+ of $version} for $system ($architecture) in ${place%/}. It has these:" >&2
        list_systems >&2
        fail "Nothing is installed. You can build it: $pages/building.md"
    fi
    [ -z "$other" ] || fail "There are several packages for this system, such as $package and $other." \
        "Say which one with --version. Nothing is installed."
    case $package in
    *[!0-9A-Za-z._+~-]*) fail "SHA256SUMS has a name that no package has. Nothing is installed." ;;
    esac
    case $sum in *[!0-9a-f]*) sum= ;; esac
    [ ${#sum} = 64 ] || fail "SHA256SUMS has no right sum for $package. Nothing is installed."
}

load_package() {
    say "Loading $package"
    file=$work/$package
    code=0
    fetch "$place" "$package" "$file" || code=$?
    [ $code != 1 ] || fail "$package is in SHA256SUMS, but not in ${place%/}. Nothing is installed."
    [ $code = 0 ] || fail "$package could not be loaded. Nothing is installed."
    real=$(sha256sum < "$file" | cut -d ' ' -f 1)
    [ "$real" = "$sum" ] || fail "$package is not the file that SHA256SUMS means, so it is damaged or false." \
        "Its sum is $real and has to be $sum. Nothing is installed."
    say "Its SHA256 sum is right"
    # apt reads it as a user of its own.
    chmod 755 "$work"
    chmod 644 "$file"
}

# Whether the installed one is newer than the package, in `newer`.
compare() {
    newer=no
    case $kind in
    debian) offered=$(dpkg-deb --field "$file" Version) || offered= ;;
    fedora) offered=$(rpm --query --queryformat '%{VERSION}-%{RELEASE}' --package "$file" 2> /dev/null) ||
        offered= ;;
    arch) offered=$(LC_ALL=C pacman --query --file "$file" | cut -d ' ' -f 2) ;;
    esac
    [ -n "$offered" ] || fail "$package cannot be read. Nothing is installed."
    [ -n "$installed" ] || return 0
    case $kind in
    debian) ! dpkg --compare-versions "$installed" gt "$offered" || newer=yes ;;
    fedora) [ "$(rpm --eval "%{lua:print(rpm.vercmp('$installed', '$offered'))}")" != 1 ] || newer=yes ;;
    arch) [ "$(vercmp "$installed" "$offered")" != 1 ] || newer=yes ;;
    esac
}

has_one_of() {
    for program; do
        ! have "$program" || return 0
    done
    return 1
}

# What the first start needs, and pacman does not install by itself.
choose_programs() {
    programs="grim slurp wl-clipboard wireplumber xdg-desktop-portal xdg-desktop-portal-gtk xdg-desktop-portal-wlr"
    programs="$programs xorg-xwayland"
    has_one_of swaylock hyprlock gtklock waylock || programs="swaylock $programs"
    has_one_of foot kitty alacritty ghostty wezterm konsole ptyxis kgx gnome-terminal xfce4-terminal xterm ||
        programs="foot $programs"
    has_one_of fuzzel wofi || programs="fuzzel $programs"
    [ -e /usr/share/icons/default/index.theme ] || programs="$programs adwaita-cursors default-cursors"
    # foot does not start without one.
    { have fc-list && [ -n "$(fc-list | head -n 1)" ]; } || programs="$programs ttf-dejavu"
}

install_package() {
    case $kind in
    debian)
        say "Installing it with apt${root:+ and $root}, with a terminal, a launcher and what else it recommends"
        back=
        [ $newer = no ] || back=--allow-downgrades
        # Old lists are often good enough, and what is wrong with them is said there.
        as_root "Installing Luminus" 'export DEBIAN_FRONTEND=noninteractive
            apt-get --quiet=2 -o DPkg::Lock::Timeout=120 update || echo "Going on with the old lists of apt" >&2
            apt-get --quiet --yes -o DPkg::Lock::Timeout=120 -o Dpkg::Options::=--force-confdef \
                -o Dpkg::Options::=--force-confold $2 install "$1"' sh "$file" "$back" ;;
    fedora)
        say "Installing it with dnf${root:+ and $root}, with a terminal, a launcher and what else it recommends"
        verb=install
        [ $newer = no ] || verb=downgrade
        as_root "Installing Luminus" 'dnf "$2" --assumeyes "$1"' sh "$file" $verb ;;
    arch)
        programs=
        [ -n "$installed" ] || choose_programs
        say "Installing it with pacman${root:+ and $root}. On Arch everything has to fit together, so this also" \
            "brings the whole system up to date."
        [ -z "$programs" ] || say "These come along: $programs"
        as_root "Installing Luminus" 'pacman -Syu --noconfirm --noprogressbar || exit 1
            pacman -U --noconfirm --noprogressbar "$1" || exit 1
            [ -z "$2" ] || pacman -S --needed --asdeps --noconfirm --noprogressbar $2 ||
                echo "Luminus is installed, but not all of these: $2" >&2' sh "$file" "$programs" ;;
    esac
}

# Nobody should find out at the login screen that it does not work.
look_at_result() {
    before=$installed
    look_for_luminus
    [ "$installed" = "$offered" ] || fail "Luminus $offered did not get installed.${installed:+ There is $installed.}"
    /usr/bin/luminus example > /dev/null || fail "Luminus is installed, but does not start on this system." \
        "--remove takes it away again."
}

tell_what_is_next() {
    say ""
    say "Luminus $installed is installed."
    if [ -n "$before" ]; then
        say "If it runs already, leave it with \"luminus do end\" and start it again. This ends all programs, too."
        return 0
    fi
    say ""
    if [ -e /etc/systemd/system/display-manager.service ]; then
        say "To start it: log out, choose \"Luminus\" at the login screen, and log in. The choice is often behind a" \
            "wheel or in a list, sometimes only after you have clicked on your name."
    else
        say "To start it: this system has no login screen, so log in at a console as yourself, not as root, and type:" \
            "luminus"
    fi
    cat << END

The first keys. Super is the one with the Windows sign:
  Super+Enter   a terminal
  Super         a list of all programs
  Alt+F4        close a window
To leave, type in a terminal: luminus do end

More: $pages/start.md
END
}

main() {
    set -eu
    umask 022
    version= from= removing=no
    while [ $# -gt 0 ]; do
        case $1 in
        --version | --from)
            [ -n "${2:-}" ] || { help >&2; fail "$1 needs a word behind it."; }
            [ "$1" = --from ] || version=${2#v}
            [ "$1" = --version ] || from=$2
            shift ;;
        --remove) removing=yes ;;
        --help | -h) help; return 0 ;;
        *) help >&2; fail "There is no option $1." ;;
        esac
        shift
    done
    case $version in
    *[!0-9A-Za-z.+-]*) fail "$version is not a version." ;;
    esac
    look_at_system
    [ $removing = no ] || { remove; return 0; }

    work=$(mktemp -d) || fail "There is no place for a temporary folder."
    trap 'rm -rf "$work"' EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM HUP
    find_release
    find_package
    look_for_luminus
    [ -n "$installed" ] || [ ! -e /usr/bin/luminus ] ||
        fail "There is a Luminus in /usr/bin that you have built yourself. Remove it first: $pages/building.md#install"
    load_package
    compare
    if [ $newer = yes ] && [ -z "$version" ]; then
        say "You have Luminus $installed, which is newer than $offered. Nothing has changed." \
            "To go back, say so with --version."
        return 0
    fi
    look_for_root
    [ $kind != arch ] || [ "$ID" = arch ] || say "This is the package for Arch. Nobody has tried it on $system."
    install_package
    look_at_result
    tell_what_is_next
}

# In brackets, for half of this line would start it without its options.
{ main "$@"; }
