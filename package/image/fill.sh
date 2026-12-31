#!/bin/sh
# Turns a new Debian into that of the image: fill.sh <its folder> <the folder package> <the package>. For image.sh.
set -eu
root=$1 here=$2 package=$3
inside() { chroot "$root" env DEBIAN_FRONTEND=noninteractive HOME=/root "$@"; }

cp "$package" "$root/tmp/luminus.deb"
inside apt-get --quiet=2 --yes --no-install-recommends install /tmp/luminus.deb
rm "$root/tmp/luminus.deb"
cp -r "$here/image/system/." "$root/"
cp "$here/report.sh" "$root/usr/local/bin/luminus-report"
chmod 755 "$root/usr/local/bin/luminus-report"

mkdir -p "$root/etc/skel/.config/luminus"
{ inside luminus example; cat "$here/image/settings.conf"; } > "$root/etc/skel/.config/luminus/luminus.conf"
# The letters of the password are at the same place on the keyboards of nearly all countries.
inside useradd --create-home --shell /bin/bash --groups sudo,systemd-journal live
echo live:live | inside chpasswd
inside passwd --quiet --lock root
echo luminus > "$root/etc/hostname"
printf '127.0.0.1 localhost luminus\n::1 localhost luminus\n' > "$root/etc/hosts"
echo LANG=C.UTF-8 > "$root/etc/default/locale"
# Each start is a new computer.
: > "$root/etc/machine-id"
rm -f "$root/etc/resolv.conf" "$root/var/lib/dbus/machine-id"
ln -s /run/NetworkManager/resolv.conf "$root/etc/resolv.conf"

# Nothing looks for updates, and nothing cares for disks.
for unit in apt-daily.timer apt-daily-upgrade.timer dpkg-db-backup.timer e2scrub_all.timer e2scrub_reap.service \
    fstrim.timer man-db.timer; do
    ln -sf /dev/null "$root/etc/systemd/system/$unit"
done

# Everything is up to date, or systemd would write some lists again at each start.
touch "$root/etc/.updated" "$root/var/.updated"
