#!/bin/sh
# Says what a report about Luminus needs, without private things: report.sh. Start it in a terminal of Luminus.
# It leaves out the name of the person, of the computer and of its networks, the titles of windows, and the numbers of
# screens. Read it all the same before you send it to anybody.
# In the image to try Luminus it is the command `luminus-report`.
set -u
person=$(id -un) computer=$(uname -n)

part() { printf '\n## %s\n\n' "$1"; }
# Names become dots, but not inside of longer words. A short or usual one, as in the image, tells nothing.
clean() {
    set -- -e 's/\([Ss]erial\)[: ].*/\1: .../' -e "s|$HOME|~|g"
    case $person in live | root) ;; *) set -- "$@" -e "s/\\b$person\\b/.../g" ;; esac
    case $computer in luminus | localhost) ;; *) set -- "$@" -e "s/\\b$computer\\b/.../g" ;; esac
    sed "$@"
}

{
    echo "# Luminus on real hardware"
    part "The system"
    . /etc/os-release
    echo "System: ${PRETTY_NAME:-$ID}"
    echo "Kernel: $(uname -r) $(uname -m)"
    for file in sys_vendor product_name product_version; do
        cat "/sys/class/dmi/id/$file" 2> /dev/null
    done | sed 's/^/Computer: /'
    if command -v dpkg-query > /dev/null; then
        dpkg-query --show luminus 2> /dev/null
    elif command -v rpm > /dev/null; then
        rpm --query luminus
    elif command -v pacman > /dev/null; then
        pacman -Q luminus
    fi
    echo "It runs as: $(ps -C luminus,luminus-plain -o comm= | sort -u | paste -sd' ')"

    part "Graphics cards"
    for card in /sys/class/drm/card[0-9] /sys/class/drm/card[0-9][0-9]; do
        [ -e "$card/device" ] || continue
        driver=$(basename "$(readlink -f "$card/device/driver")")
        echo "${card##*/}: driver $driver, $(cat "$card/device/vendor" "$card/device/device" 2> /dev/null | paste -sd:)"
    done
    ! command -v lspci > /dev/null || lspci -nn | grep -E 'VGA|3D|Display'

    part "Screens"
    if command -v wlr-randr > /dev/null && [ -n "${WAYLAND_DISPLAY:-}" ]; then
        # Behind the name of a screen stands its number once more.
        wlr-randr 2>&1 | sed 's/^\([^ ]*\) ".*"$/\1/'
    fi
    luminus get screens 2>&1 | sed 's/"description":"[^"]*",//g'

    part "Mice, touchpads, keyboards"
    sed -n 's/^N: Name=//p' /proc/bus/input/devices

    part "Settings that are not the usual ones"
    grep -vE '^[[:space:]]*(#|$)' "${XDG_CONFIG_HOME:-$HOME/.config}/luminus/luminus.conf" 2> /dev/null
    luminus check 2>&1

    part "Log"
    # Where it is depends on the login screen, so take all that Luminus has written since the computer was started.
    journalctl --boot --output=cat _COMM=luminus + _COMM=luminus-plain 2> /dev/null |
        grep -E '\[(ERROR|INFO)\]' | tail -n 300
} | clean
