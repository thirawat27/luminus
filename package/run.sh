#!/bin/sh
# Does in a container of a distribution what CI does, on any computer with Docker:
#   run.sh <distribution> test [test]...     builds Luminus and runs all tests, or those with these names
#   run.sh <distribution> checked [test]...  the same with the memory checkers
#   run.sh <distribution> package <folder>   makes the package there
#   run.sh <distribution> try <folder>       installs it in a clean system and opens a window in it
#   run.sh <distribution> install <folder>   does with it what package/install.sh does with a release, and looks at that
#   run.sh <distribution> programs <folder> [trial]...  uses it there with real programs: see tests/real/programs.py
#   run.sh <distribution> load <folder> [seconds]       opens, closes and changes much in it, and watches its memory
#   run.sh debian image <folder>             makes an image for a USB stick with the package there, to try Luminus
#   run.sh debian machine <folder> [word]... starts that image in a virtual machine and tests it: see machine.sh
# `programs` and `load` are for debian and arch. LUMINUS_KEPT names a folder for the logs and pictures of what went wrong.
# The distributions are debian, ubuntu, fedora and arch. The libraries that Luminus brings along are kept in a volume of
# Docker, or in the folder that LUMINUS_LIBRARIES names. LUMINUS_CARD names the graphics card where this script cannot see
# it, such as /dev/dri/card0 for Docker on Windows, and LUMINUS_DOCKER has more words for `docker run`, such as
# "--memory 3g --cpuset-cpus 0-3" for a computer that has other work. The project is only read.
set -eu
usage() { sed -n '2,/^set/s/^# \{0,1\}//p' "$0" >&2; exit 2; }
[ $# -ge 2 ] || usage
name=$1 what=$2
shift 2
case $name in
debian) system=debian:trixie ;;
ubuntu) system=ubuntu:26.04 ;;
fedora) system=registry.fedoraproject.org/fedora:45 ;;
arch) system=archlinux:base ;;
*) usage ;;
esac

# Git Bash would take the paths in the container for those of Windows.
export MSYS_NO_PATHCONV=1
where() { (cd "$1" && { pwd -W 2> /dev/null || pwd; }); }
here=$(where "$(dirname "$0")")
root=$(where "$here/..") inside=/work
# As long as Luminus is a part of Plumora it needs what lies beside it there.
[ -d "$root/protocol" ] || { inside=/work/${root##*/}; root=$(where "$root/.."); }
libraries=${LUMINUS_LIBRARIES:-luminus-libraries-$name}
card=${LUMINUS_CARD:-}
if [ -z "$card" ] && [ -e /dev/dri/renderD128 ]; then
    for card in /sys/class/drm/renderD128/device/drm/card*; do card=/dev/dri/${card##*/}; done
fi
# Drawing without a real card asks for memory in a way that only the file `card` allows, so it is there as both.
card=${card:+--device $card --device $card:/dev/dri/renderD128}

# The screens of the tests lie in shared memory, and the 64 MB that Docker gives are too few for all at once.
start() {
    # shellcheck disable=SC2086
    docker run --rm --init --shm-size 1g $card ${LUMINUS_DOCKER:-} --volume "$root:/work:ro" "$@"
}
built() {
    log=$(mktemp)
    docker build --progress plain --build-arg "IMAGE=$system" --tag "luminus-build-$name" "$here" > "$log" 2>&1 ||
        { tail -n 60 "$log" >&2; exit 1; }
    rm "$log"
    start --volume "$libraries:/usr/lib/luminus" "$@"
}

case $what in
test) built "luminus-build-$name" sh "$inside/package/test.sh" "$@" ;;
checked) built "luminus-build-$name" sh "$inside/package/test.sh" --checked "$@" ;;
package)
    [ $# = 1 ] || usage
    mkdir -p "$1"
    built --volume "$(where "$1"):/out" "luminus-build-$name" sh "$inside/package/make.sh" /out ;;
try)
    [ $# = 1 ] || usage
    docker pull --quiet "$system" > /dev/null
    start --volume "$(where "$1"):/out:ro" "$system" sh -c "set -- /out/luminus*; [ \$# = 1 ] ||
        { echo 'there has to be one package' >&2; exit 1; }; exec sh $inside/package/try.sh \"\$1\"" ;;
install)
    [ $# = 1 ] || usage
    docker pull --quiet "$system" > /dev/null
    start --volume "$(where "$1"):/out:ro" "$system" sh "$inside/package/tryinstall.sh" /out ;;
programs | load)
    [ $# -ge 1 ] || usage
    made=$(where "$1")
    shift
    kept=
    [ -z "${LUMINUS_KEPT:-}" ] || { mkdir -p "$LUMINUS_KEPT" && kept="--volume $(where "$LUMINUS_KEPT"):/kept"; }
    docker pull --quiet "$system" > /dev/null
    # shellcheck disable=SC2086
    start $kept --volume "$made:/out:ro" "$system" sh -c "exec sh $inside/package/programs.sh /out/luminus* $what.py \"\$@\"" \
        sh "$@" ;;
image | machine)
    [ "$name" = debian ] && [ $# -ge 1 ] || usage
    folder=$(where "$1")
    shift
    # Without it the virtual machine is many times slower.
    fast=
    [ ! -e /dev/kvm ] || fast="--device /dev/kvm"
    docker pull --quiet "$system" > /dev/null
    # shellcheck disable=SC2086
    start $fast --volume "$folder:/out" "$system" sh "$inside/package/$what.sh" /out "$@" ;;
*) usage ;;
esac
