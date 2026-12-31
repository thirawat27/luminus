#!/bin/sh
# Shows the lines that come in as a list, and says which one was chosen. When there is nothing to show a list with it says
# nothing, and then nothing is shared.
has() { command -v "$1" > /dev/null; }
if has fuzzel; then exec fuzzel --dmenu --prompt 'Share: '; fi
if has wofi; then exec wofi --dmenu --prompt 'Share'; fi
if has rofi; then exec rofi -dmenu -p 'Share'; fi
if has wmenu; then exec wmenu -p 'Share:'; fi
if has bemenu; then exec bemenu -p 'Share:'; fi
exit 1
