#!/bin/sh
# Luminus runs this as a trusted program. It starts the part of the desktop portal that shows a screen to programs which
# ask for it, such as a browser, once the person has chosen which one. Without a config of its own that part would show
# the first screen when nothing is installed to choose with, so it gets one that asks first.
# The pictures of the screen that it keeps in /tmp are for nobody else at this computer.
umask 077
here=$(cd "$(dirname "$0")" && pwd)
own=${XDG_CONFIG_HOME:-$HOME/.config}/xdg-desktop-portal-wlr/config
[ -e "$own" ] || own=$here/share.conf
for folder in /usr/libexec /usr/lib /usr/lib/xdg-desktop-portal-wlr /usr/local/libexec; do
    [ ! -f "$folder/xdg-desktop-portal-wlr" ] || { program=$folder/xdg-desktop-portal-wlr; break; }
done
[ -n "${program:-}" ] || exit 0
case $WAYLAND_DISPLAY in /*) socket=$WAYLAND_DISPLAY ;; *) socket=$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY ;; esac
# It ends together with PipeWire, and at once when that is not there yet. So it gets some more turns, but does not take
# the place of another one that somebody has started meanwhile.
replace=--replace
for turn in 1 2 3 4 5 6 7 8 9 10; do
    "$program" $replace --config "$own" || true
    replace=
    sleep 2
    [ -S "$socket" ] || exit 0
done
