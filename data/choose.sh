#!/bin/sh
# Shows the lines that come in as a list, and says which one was chosen: choose.sh [name of the list]. When there is
# nothing to show a list with it says nothing, and then nothing is shared.
name=${1:-Share}
has() { command -v "$1" > /dev/null; }
if has fuzzel; then exec fuzzel --dmenu --prompt "$name: "; fi
if has wofi; then exec wofi --dmenu --prompt "$name"; fi
if has rofi; then exec rofi -dmenu -p "$name"; fi
if has wmenu; then exec wmenu -p "$name:"; fi
if has bemenu; then exec bemenu -p "$name:"; fi
exit 1
