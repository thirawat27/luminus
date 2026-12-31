#!/bin/sh
# Makes an image for a USB stick from which a computer starts and tries Luminus: image.sh <folder with the package>
# It needs a container with Debian that is thrown away afterwards, no loop devices and no rights beyond that. See
# `image` of package/run.sh. The system is Debian with the package of the folder, and the stick is only read.
set -eu
umask 022
[ -e /.dockerenv ] || { echo "this is not a container" >&2; exit 1; }
[ $# -eq 1 ] || { sed -n '2,/^set/s/^# \{0,1\}//p' "$0" >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
out=$(cd "$1" && pwd)
set -- "$out"/luminus_*_amd64.deb
[ $# = 1 ] && [ -f "$1" ] || { echo "there has to be one package for Debian in $out" >&2; exit 1; }
package=$1
image=$out/try-luminus-$(sh "$here/version.sh").iso
sh "$here/system.sh" install image-make

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
root=$work/root stick=$work/stick
mkdir -p "$stick/boot/grub/i386-pc" "$stick/.disk" "$work/efi"

# The words end up in the shell that mmdebstrap starts, so they are few and plain.
export root here package
. /etc/os-release
mmdebstrap --mode=root --variant=apt --format=directory --aptopt='APT::Install-Recommends "false"' \
    --components="main non-free-firmware" --include="$(grep -v '^#' "$here/needs/debian-image" | paste -sd,)" \
    --essential-hook='cp -r "$here/image/system/etc/initramfs-tools" "$root/etc/"' \
    --customize-hook='sh "$here/image/fill.sh" "$root" "$here" "$package"' \
    "$VERSION_CODENAME" "$root" > "$work/log" 2>&1 || { tail -n 60 "$work/log" >&2; exit 1; }

cp "$root"/boot/vmlinuz-* "$stick/boot/vmlinuz"
cp "$root"/boot/initrd.img-* "$stick/boot/initrd"
mksquashfs "$root" "$stick/system.squashfs" -comp zstd -Xcompression-level 15 -b 1M -wildcards -quiet -no-progress \
    -e 'boot/*' 'dev/*' 'proc/*' 'run/*' 'sys/*' 'tmp/*' 'var/cache/apt/*' 'var/lib/apt/lists/*'
cp "$here/image/grub.cfg" "$stick/boot/grub/"
# GRUB, as Debian has signed it, looks for the medium with this file.
echo "Luminus $(sh "$here/version.sh"), on Debian $VERSION_ID" > "$stick/.disk/info"

# How computers with UEFI start it, also with Secure Boot: with what Microsoft and Debian have signed.
(cd "$work/efi" && apt-get --quiet=2 download shim-signed shim-helpers-amd64-signed \
    grub-efi-amd64-signed) > "$work/log" 2>&1 ||
    { cat "$work/log" >&2; exit 1; }
for file in "$work"/efi/*.deb; do dpkg-deb -x "$file" "$work/efi"; done
truncate -s 8M "$work/efi.img"
mkfs.vfat -n EFI "$work/efi.img" > /dev/null
mmd -i "$work/efi.img" ::/EFI ::/EFI/BOOT
mcopy -i "$work/efi.img" "$work/efi/usr/lib/shim/shimx64.efi.signed" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i "$work/efi.img" "$work/efi/usr/lib/shim/mmx64.efi.signed" ::/EFI/BOOT/mmx64.efi
mcopy -i "$work/efi.img" "$work/efi/usr/lib/grub/x86_64-efi-signed/gcdx64.efi.signed" ::/EFI/BOOT/grubx64.efi

# And how older ones do.
cp /usr/lib/grub/i386-pc/*.mod /usr/lib/grub/i386-pc/*.lst "$stick/boot/grub/i386-pc/"
grub-mkimage --format i386-pc-eltorito --prefix /boot/grub --output "$stick/boot/grub/start.img" \
    biosdisk iso9660 part_gpt part_msdos normal linux search search_label halt echo

rm -f "$image" "$image.sha256"
xorriso -as mkisofs -quiet -r -J -joliet-long -V LUMINUS -o "$image" \
    --grub2-mbr /usr/lib/grub/i386-pc/boot_hybrid.img -partition_offset 16 --mbr-force-bootable \
    -append_partition 2 C12A7328-F81F-11D2-BA4B-00A0C93EC93B "$work/efi.img" -appended_part_as_gpt \
    -iso_mbr_part_type EBD0A0A2-B9E5-4433-87C0-68B6B72699C7 \
    -c /boot/grub/catalog -b /boot/grub/start.img -no-emul-boot -boot-load-size 4 -boot-info-table --grub2-boot-info \
    -eltorito-alt-boot -e '--interval:appended_partition_2:::' -no-emul-boot "$stick"
(cd "$out" && sha256sum "${image##*/}" > "${image##*/}.sha256")
ls -lh "$image"
