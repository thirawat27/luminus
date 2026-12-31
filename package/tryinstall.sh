#!/bin/sh
# Tries package/install.sh in a system that has nothing of Luminus yet, with a GitHub that is only a folder here:
# tryinstall.sh <folder with one package>. Never run it on a computer that you use: it is for a container of
# package/run.sh.
set -eu
[ -e /.dockerenv ] || { echo "this is not a container" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
set -- "$1"/luminus*
[ $# = 1 ] && [ -f "$1" ] || { echo "there has to be one package" >&2; exit 1; }
made=$1 name=$(basename "$1")
version=$(sh "$here/version.sh")
kind=$(sh "$here/system.sh" kind)
. /etc/os-release

work=/tmp/tryinstall
web=$work/web log=$work/log
github=$web/thirawat27/luminus/releases
# The temporary folders of install.sh go here, to see whether one stays. wget 2 leaves files of its own.
export TMPDIR=$work/tmp
mkdir -p "$github" $TMPDIR
chmod 1777 $TMPDIR
running=
# shellcheck disable=SC2086
trap '[ -z "$running" ] || kill $running 2> /dev/null || true' EXIT

fail() { echo "$1" >&2; tail -n 60 $log >&2; exit 1; }
version_of_luminus() {
    case $kind in
    debian) dpkg-query --show --showformat '${Version}' luminus 2> /dev/null || true ;;
    fedora) ! rpm --query luminus > /dev/null || rpm --query --queryformat '%{VERSION}-%{RELEASE}' luminus ;;
    arch) pacman --query luminus 2> /dev/null || true ;;
    esac
}
nothing_is_there() {
    [ -z "$(find /usr /etc /opt -name '*luminus*' | tee -a $log)" ] || fail "$1: there are files of Luminus"
    [ -z "$(version_of_luminus)" ] || fail "$1: the package is there"
}
nothing_is_left() { [ -z "$(find $TMPDIR -mindepth 1 -type d | tee -a $log)" ] || fail "$1: a temporary folder has stayed"; }

# refused <what> <what it says> <command>...: it fails, says why, and changes nothing.
refused() {
    what=$1 why=$2
    shift 2
    before=$(version_of_luminus)
    ! "$@" > $log 2>&1 < /dev/null || fail "$what is not refused"
    grep -qF -- "$why" $log || fail "$what: it does not say \"$why\""
    [ "$(version_of_luminus)" = "$before" ] || fail "$what: something has changed"
    [ -n "$before" ] || nothing_is_there "$what"
    nothing_is_left "$what"
    echo "refused: $what"
}
# works <what> <what it says> <command>...
works() {
    what=$1 why=$2
    shift 2
    "$@" > $log 2>&1 < /dev/null || fail "$what does not work"
    grep -qF -- "$why" $log || fail "$what: it does not say \"$why\""
    nothing_is_left "$what"
    echo "works: $what"
}
is_version() { [ "$(version_of_luminus)" = "$1" ] || fail "$2: there is $(version_of_luminus) and not $1"; }

# The list of a release has more than the one package for this system.
sums() {
    (cd "$1" && sha256sum -- luminus*)
    for other in "luminus_$2-debian99_amd64.deb" "luminus_$2-ubuntu99.04_amd64.deb" "luminus-$2-1.fc99.x86_64.rpm" \
        "luminus-$2-1-riscv64.pkg.tar.zst" "luminus-$2.tar.gz"; do
        echo "$(echo "$other" | sha256sum | cut -d ' ' -f 1)  $other"
    done
}
# Each case has a folder of its own, in which all is right at first.
count=0
fresh() {
    count=$((count + 1))
    files=$web/files$count
    mkdir "$files"
    cp "$made" "$files/"
    sums "$files" "$version" > "$files/SHA256SUMS"
}
from_folder() { sh "$here/install.sh" --from "$files" "$@"; }

nothing_is_there "Before the start"

# What is not right is not installed.
fresh
echo more >> "$files/$name"
refused "a package that is not that of its sum" "it is damaged or false" from_folder
fresh
mv "$files/SHA256SUMS" "$files/sums"
refused "a folder without sums" "There is no SHA256SUMS" from_folder
fresh
sed -i "s/^[0-9a-f]* \(.*$name\)\$/abc \1/" "$files/SHA256SUMS"
refused "a sum that is none" "no right sum" from_folder
fresh
grep -F "$name" "$files/SHA256SUMS" > $work/line
cat $work/line >> "$files/SHA256SUMS"
refused "a package that is there twice" "twice" from_folder
fresh
grep -vF "$name" "$files/SHA256SUMS" > $work/lines
cat $work/lines > "$files/SHA256SUMS"
refused "a list without a package for this system" "There is no package" from_folder
for system in "Debian 99 (amd64)" "Ubuntu 99.04 (amd64)" "Fedora 99 (x86_64)" "Arch (riscv64)"; do
    grep -qxF "  $system" $log || fail "It does not say that there is a package for $system"
done
fresh
mv "$files/$name" "$files/elsewhere"
refused "a package that is only in the list" "but not in" from_folder
fresh
refused "a version that is not there" "There is no package of 9.9.9" from_folder --version 9.9.9
refused "a version that is none" "is not a version" from_folder --version '1/..'
refused "an unknown option" "There is no option" from_folder --nonsense
refused "a folder that is not there" "There is no folder" sh "$here/install.sh" --from $work/nowhere

# Another system is one that says so.
mv /etc/os-release $work/real
ln -s $work/os-release /etc/os-release
printf 'ID=slackware\nVERSION_ID=15.0\nPRETTY_NAME="Slackware 15.0"\n' > $work/os-release
refused "another distribution" "There is no package for Slackware 15.0" from_folder
if [ "$kind" != arch ]; then
    printf 'ID=%s\nVERSION_ID=1\nPRETTY_NAME="%s 1"\n' "$ID" "$NAME" > $work/os-release
    refused "another version of this distribution" "There is no package for $NAME 1" from_folder
fi
mv -f $work/real /etc/os-release

# A file of which only the beginning has come does nothing and says nothing: cut at some lines, and at each letter of
# the end. Without the last new line it is whole.
length=$(wc -c < "$here/install.sh")
for size in $(head -n -1 "$here/install.sh" | awk '{ all += length($0) + 1 } NR % 7 == 0 { print all }') \
    $(seq $((length - 60)) $((length - 2))); do
    head -c "$size" "$here/install.sh" > $work/part
    sh $work/part --from "$files" > $log 2> /dev/null < /dev/null || true
    [ ! -s $log ] || fail "The first $size bytes of install.sh do something"
done
nothing_is_there "A part of install.sh"
echo "refused: a part of install.sh"

# A GitHub of our own. Its files are those of release.yml, where a name has no ~.
{ case $kind in
debian) apt-get --quiet=2 update && apt-get --quiet=2 --yes --no-install-recommends install \
    curl openssl python3 sudo wget ;;
fedora) dnf --quiet install --assumeyes --setopt=install_weak_deps=False curl openssl python3 rpm-build sudo wget ;;
arch) pacman -Syu --noconfirm --needed --noprogressbar curl openssl python sudo wget ;;
esac; } > $log 2>&1 || fail "What this test needs cannot be installed"
port=8399
hub=http://127.0.0.1:$port
sed -e "s|https://github.com/|$hub/|" -e "s|https://api.github.com/|$hub/|" "$here/install.sh" > $web/install.sh
! grep 'https://[a-z]' $web/install.sh || fail "install.sh has other addresses than this test"
python3 -m http.server --bind 127.0.0.1 --directory $web $port > $work/server 2>&1 &
running=$!
soon() { # <command>...
    tries=0
    until "$@"; do
        tries=$((tries + 1))
        [ $tries -lt 100 ] || return 1
        sleep 0.2
    done
}
soon curl --fail --silent --output /dev/null $hub/install.sh || fail "There is no server"
release() { # <version> <package>
    mkdir -p "$github/download/v$1"
    cp "$2" "$github/download/v$1/$(basename "$2" | tr '~' .)"
    sums "$github/download/v$1" "$1" > "$github/download/v$1/SHA256SUMS"
}

# A person who is not root and has sudo. This system may reach its packages in a way that only its variables know.
useradd --create-home you
printf 'you ALL=(ALL) NOPASSWD: ALL\nDefaults !env_reset\n' > /etc/sudoers.d/you
mkdir -p /home/you/.config/luminus
echo 'gap = 7' > /home/you/.config/luminus/luminus.conf
chown -R you /home/you
# As the pages say it. What stands behind the script shows that nobody else has read from it.
cat > $work/as-you << END
{ curl -fsSL $hub/install.sh; echo 'echo "the end is read"'; } | sh -s -- "\$@"
END
as_you() { su you -c "sh $work/as-you $*"; }

! as_you > $log 2>&1 || true
grep -qF "There is no release of Luminus yet" $log || fail "It does not say that there is no release"
nothing_is_there "A GitHub without a release"
echo "refused: a GitHub without a release"
release "$version" "$made"
mkdir -p $web/repos/thirawat27/luminus
printf '[\n  {\n    "url": "x",\n    "tag_name": "v%s",\n    "prerelease": true\n  }\n]\n' "$version" \
    > $web/repos/thirawat27/luminus/releases
echo mine > /usr/bin/luminus
as_you > $log 2>&1 || true
grep -qF "built yourself" $log || fail "It does not tell of one that was built here"
[ "$(cat /usr/bin/luminus)" = mine ] || fail "One that was built here is overwritten"
rm /usr/bin/luminus
nothing_is_there "One that was built here"
echo "refused: a system with one that was built there"

# The first time, with a login screen.
mkdir -p /etc/systemd/system
echo > /etc/systemd/system/display-manager.service
works "one line, as a person with sudo" 'choose "Luminus" at the login screen' as_you
grep -qxF "the end is read" $log || fail "Something has read the script that was for sh"
first=$(version_of_luminus)
[ -n "$first" ] || fail "The package is not there"
[ -e /usr/share/wayland-sessions/luminus.desktop ] || fail "It cannot be chosen at the login screen"
for program in luminus luminus-plain foot fuzzel grim Xwayland; do
    command -v $program > /dev/null || fail "There is no $program"
done
[ -n "$(find /usr/lib* -name xdg-desktop-portal-wlr)" ] || fail "There is no xdg-desktop-portal-wlr"
[ -n "$(find /usr/share/icons/*/cursors/ -name left_ptr)" ] || fail "There is no picture of a pointer"
[ -e /usr/share/icons/default/index.theme ] || fail "Nobody finds the picture of a pointer"
luminus example > $work/example
grep -q '^#gap' $work/example || fail "luminus says nothing"

# The first start: the actions of the keys for a terminal and for a launcher open them.
export XDG_RUNTIME_DIR=$work/run WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman LC_ALL=C.UTF-8
mkdir -m 700 $XDG_RUNTIME_DIR
luminus-plain --ready 3 3> $work/ready > $log 2>&1 &
manager=$!
running="$running $manager"
soon test -s $work/ready || fail "Luminus does not start"
WAYLAND_DISPLAY=$(head -n 1 $work/ready)
export WAYLAND_DISPLAY
has_terminal() { luminus get windows 2> /dev/null | grep -q '"program":"foot"'; }
has_launcher() { grep -qsx fuzzel /proc/[0-9]*/comm; }
luminus do terminal
soon has_terminal || fail "No terminal opens"
luminus do launcher
soon has_launcher || fail "No launcher opens"
# One that cannot open goes away at once.
sleep 1
has_launcher || fail "The launcher does not stay"
kill $manager
wait $manager || fail "Luminus does not end well"
unset WAYLAND_DISPLAY
echo "works: a terminal and a launcher at the first start"

works "the same again" "is installed" as_you
is_version "$first" "The same again"

# An older version, which has nothing but a program that does nothing.
old=$work/old
mkdir -p $old/root/usr/bin
printf '#!/bin/sh\n' > $old/root/usr/bin/luminus
chmod 755 $old/root/usr/bin/luminus
case $kind in
debian)
    mkdir $old/root/DEBIAN
    printf 'Package: luminus\nVersion: 0.0.1+%s\nArchitecture: all\nMaintainer: Nobody\nDescription: old\n' \
        "$ID$VERSION_ID" > $old/root/DEBIAN/control
    old_package=$old/luminus_0.0.1-$ID${VERSION_ID}_$(dpkg --print-architecture).deb
    dpkg-deb --root-owner-group --build $old/root "$old_package" > $log ;;
fedora)
    printf '%s\n' 'Name: luminus' 'Version: 0.0.1' "Release: 1.fc$VERSION_ID" 'Summary: old' 'License: none' \
        '%description' old '%install' "cp -a $old/root/. %{buildroot}/" '%files' /usr/bin/luminus > $old/spec
    rpmbuild -bb --quiet --define "_topdir $old/rpm" --define "_rpmdir $old/made" $old/spec > $log 2>&1 ||
        fail "There is no old one"
    old_package=$(echo $old/made/*/*.rpm) ;;
arch)
    printf '%s\n' 'pkgname = luminus' 'pkgver = 0.0.1-1' 'pkgdesc = old' 'arch = any' 'size = 1' > $old/root/.PKGINFO
    old_package=$old/luminus-0.0.1-1-$(uname -m).pkg.tar.zst
    bsdtar -C $old/root --zstd -cf "$old_package" .PKGINFO usr ;;
esac
release 0.0.1 "$old_package"
works "going back to an older version" "Luminus 0.0.1" as_you --version 0.0.1
[ "$(version_of_luminus)" != "$first" ] && [ ! -e /usr/bin/luminus-plain ] || fail "It has not gone back"
works "up to date again" "is installed" as_you
is_version "$first" "Up to date again"
[ -e /usr/bin/luminus-plain ] || fail "Up to date again: files are missing"
# Now the older one is what GitHub calls the latest.
mkdir "$github/latest"
cp -r "$github/download/v0.0.1" "$github/latest/download"
works "a newer one than the latest stays" "Nothing has changed" as_you
is_version "$first" "A newer one than the latest"
as_you --version 9.9.9 > $log 2>&1 || true
grep -qF "Is there a version 9.9.9?" $log || fail "It does not say that there is no version 9.9.9"
is_version "$first" "A version without a release"

works "removing" "Luminus is removed" as_you --remove
nothing_is_there "Removing"
[ "$(cat /home/you/.config/luminus/luminus.conf)" = "gap = 7" ] || fail "The settings are gone"
works "removing what is not there" "nothing to remove" as_you --remove

# As root, without a login screen, and with wget, for a new Debian has no curl.
rm /etc/systemd/system/display-manager.service
mv "$(command -v curl)" $work/curl
fresh
with_wget() { wget -qO- $hub/install.sh | sh -s -- --from "$hub/files$count"; }
works "with wget, as root" "this system has no login screen" with_wget
is_version "$first" "With wget"
# An address with https that sends everybody on to one without it, where others can change what comes.
openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=localhost -addext subjectAltName=DNS:localhost \
    -keyout $work/key -out $work/certificate 2> /dev/null
cat > $work/away.py << END
import http.server, ssl
class Away(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(302)
        self.send_header("Location", "$hub" + self.path)
        self.end_headers()
server = http.server.HTTPServer(("127.0.0.1", 8398), Away)
context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
context.load_cert_chain("$work/certificate", "$work/key")
server.socket = context.wrap_socket(server.socket, server_side=True)
server.serve_forever()
END
python3 $work/away.py > /dev/null 2>&1 &
running="$running $!"
echo "ca_certificate = $work/certificate" > $work/wgetrc
export WGETRC=$work/wgetrc WGET2RC=$work/wgetrc
away=https://localhost:8398
soon wget --quiet --output-document=$work/example $away/install.sh || fail "There is no server with https"
refused "with wget, an address that leads to one without https" "could not be loaded" \
    sh "$here/install.sh" --from $away/files$count
luminus example > $work/example
works "removing as root" "Luminus is removed" sh "$here/install.sh" --remove
nothing_is_there "Removing as root"
echo "package/install.sh does on $PRETTY_NAME what docs/install.md says"
