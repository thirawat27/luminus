#!/bin/sh
# Installs a package in a system that has nothing of Luminus yet, and uses it there with real programs, as a person does:
# programs.sh <package> <script of tests/real> [word]...
# Never run it on a computer that you use: it is for a container of package/run.sh.
set -eu
[ -e /.dockerenv ] || { echo "this is not a container" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
package=$1 script=$2
shift 2
sh "$here/system.sh" add "$package"
sh "$here/system.sh" install programs

# Somebody with a password, for the lock screen.
useradd --create-home --shell /bin/bash trial
echo trial:secret | chpasswd
own=$(id -u trial)
mkdir -p "/run/user/$own" /home/trial/.config/luminus /tmp/.X11-unix
chmod 1777 /tmp/.X11-unix
real=$(cd "$here/../tests/real" && pwd)
card=
if [ -e /dev/dri/renderD128 ]; then
    chmod a+rw /dev/dri/*
    # The Mesa of Debian 13 refuses LIBGL_ALWAYS_SOFTWARE with a card.
    card="export WLR_RENDERER_ALLOW_SOFTWARE=1 MESA_LOADER_DRIVER_OVERRIDE=kms_swrast"
else
    echo "There is no graphics card, so this is luminus-plain."
fi
# With threads, a card in software holds what it has drawn in up to 64 pictures at once, and each of these keeps its
# windows until its turn comes again, also those that have gone long ago. Without threads it keeps none of them, so what
# load.py finds is what Luminus holds.
alone=
[ "$script" != load.py ] || alone="export LP_NUM_THREADS=0"
# What shares the screen says nothing of its own accord. Here it tells each step, for when a trial of it fails.
if [ -f /usr/lib/xdg-desktop-portal-wlr ] && [ ! -e /usr/libexec/xdg-desktop-portal-wlr ]; then
    mkdir -p /usr/libexec
    printf '#!/bin/sh\nexec /usr/lib/xdg-desktop-portal-wlr -l TRACE "$@" >> ~/share.log 2>&1\n' \
        > /usr/libexec/xdg-desktop-portal-wlr
    chmod +x /usr/libexec/xdg-desktop-portal-wlr
fi
# Without a fixed threshold the C library keeps large blocks that Luminus has given back, such as pictures that a card
# in software had there. Then the memory says nothing about what Luminus itself still holds.
cat > /home/trial/begin <<EOF
export MALLOC_MMAP_THRESHOLD_=131072 MALLOC_TRIM_THRESHOLD_=131072
$alone
$card
export XDG_RUNTIME_DIR=/run/user/$own WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 LANG=C.UTF-8 LC_ALL=
export XDG_CURRENT_DESKTOP=Luminus:wlroots MOZ_DISABLE_CONTENT_SANDBOX=1 PYTHONDONTWRITEBYTECODE=1
cd
exec luminus > ~/luminus.log 2>&1
EOF
# The script is a program that Luminus trusts. It writes the settings again when it begins.
cat > /home/trial/.config/luminus/luminus.conf <<EOF
start = pipewire
start = wireplumber
start trusted = dbus-update-activation-environment --all; sh /usr/share/luminus/share.sh
start trusted = python3 $real/$script $* > ~/said 2>&1; luminus do end
EOF
chown -R trial: /home/trial "/run/user/$own"
chmod 700 "/run/user/$own"
touch /home/trial/said
chown trial: /home/trial/said
tail --follow /home/trial/said &
code=0
su trial -c 'exec dbus-run-session -- sh ~/begin' || code=$?
sleep 1
if [ -d /kept ]; then
    cp /home/trial/*.log /home/trial/*.png /kept/ 2> /dev/null || true
    chmod -R a+rX /kept  # Whoever sends them away is somebody else.
fi
[ $code = 0 ] || { echo "Luminus has ended with $code" >&2; tail -n 40 /home/trial/luminus.log >&2; exit 1; }
[ "$(cat /home/trial/result 2> /dev/null)" = right ] || { tail -n 30 /home/trial/luminus.log >&2; exit 1; }
