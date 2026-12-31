#!/bin/sh
# Looks whether package/report.sh keeps what is private in the settings to itself: report.sh <luminus>
set -eu
[ $# -eq 1 ] || { sed -n '2,/^set/s/^# \{0,1\}//p' "$0" >&2; exit 2; }
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/config/luminus"
ln -s "$1" "$work/bin/luminus"
cat > "$work/config/luminus/luminus.conf" << 'END'
gap = 7
environment MAIL_TOKEN = private-1
  Environment	OTHER = "private-2 = private-3"
screen Dell Inc. U2720Q private-4 = scale 1.5
screen HDMI-A-1 = rate 144
window firefox title *private-5* = workspace 2
window foot = maximize
END
PATH=$work/bin:$PATH XDG_CONFIG_HOME=$work/config sh "$root/package/report.sh" > "$work/report" 2>&1
failed=0
# What helps has to stay.
for line in 'gap = 7' 'environment MAIL_TOKEN = ...' 'screen Dell ... = scale 1.5' 'screen HDMI-A-1 = rate 144' \
    'window firefox title ... = workspace 2' 'window foot = maximize'; do
    grep -qxF "$line" "$work/report" || { echo "The report does not have: $line"; failed=1; }
done
! grep 'private-' "$work/report" || { echo "The report tells what is private"; failed=1; }
exit $failed
