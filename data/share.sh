#!/bin/sh
# Luminus runs this as a trusted program. It starts the part of the desktop portal that shows a screen to programs which
# ask for it, such as a browser, once the person has chosen which one. Without a config of its own that part would show the
# first screen when nothing is installed to choose with, so it gets one that asks first.
here=$(cd "$(dirname "$0")" && pwd)
own=${XDG_CONFIG_HOME:-$HOME/.config}/xdg-desktop-portal-wlr/config
[ -e "$own" ] || own=$here/share.conf
for folder in /usr/libexec /usr/lib /usr/lib/xdg-desktop-portal-wlr /usr/local/libexec; do
    [ ! -f "$folder/xdg-desktop-portal-wlr" ] || exec "$folder/xdg-desktop-portal-wlr" --replace --config "$own"
done
