#!/bin/sh
# Starts the image of image.sh in a virtual machine, and goes through a session from its login screen: what somebody
# does with a mouse, a keyboard and their eyes. machine.sh <folder with the image> [word]...
# It needs a container with Debian that is thrown away afterwards: see `machine` of package/run.sh. With /dev/kvm it takes
# a few minutes, without it about an hour. The pictures of the screen and the log go to the folder `machine` there.
# The words: `--bios` starts it as an old computer does, `--3d` has a card that can draw, which needs one here,
# `--without-driver` takes the second line of the menu, and `--only-start` ends as soon as a window was seen.
set -eu
[ -e /.dockerenv ] || { echo "this is not a container" >&2; exit 1; }
[ $# -ge 1 ] || { sed -n '2,/^set/s/^# \{0,1\}//p' "$0" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
command -v qemu-system-x86_64 > /dev/null || sh "$here/system.sh" install machine
exec python3 -B "$here/machine/session.py" "$@"
