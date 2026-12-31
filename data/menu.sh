#!/bin/sh
# The menus of Luminus, shown as a list by a program such as fuzzel: menu.sh window <id> | desktop | windows |
# end. Each line has a name, a tab, and the actions that it stands for.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
lines=$(mktemp)
trap 'rm -f "$lines"' EXIT
tab=$(printf '\t')

# Does what belongs to the line that was chosen. The first one counts when two have the same name.
choose() {
    chosen=$(cut -f1 "$lines" | sh "$here/choose.sh" "$1") || return 0
    [ -n "$chosen" ] || return 0
    # Nothing in a name or a title is ever part of a command: the line is only looked up. Some lists take spaces away.
    what=$(CHOSEN=$chosen awk -F '\t' '
        function plain(text) { sub(/^ +/, "", text); sub(/ +$/, "", text); return text }
        plain($1) == plain(ENVIRON["CHOSEN"]) { print $2; exit }' "$lines")
    [ -z "$what" ] || luminus do "$what"
}

# A line for what is so now, and another one for what is not: add_change <flag> <when it is so> <otherwise> <action>
add_change() {
    case $state in
    *"\"$1\":true"*) printf '%s\t%s, %s off\n' "$2" "$use" "$4" ;;
    *) printf '%s\t%s, %s on\n' "$3" "$use" "$4" ;;
    esac
}

case ${1:-} in
window)
    use="use $2"
    state=$(luminus get windows | sed 's/},{/}\n{/g' | grep -F "\"id\":\"$2\"") || exit 0
    {
        printf 'Close\t%s, close\n' "$use"
        printf 'Hide\t%s, hide\n' "$use"
        add_change maximized 'As large as before' 'Fill the screen' maximize
        add_change fullscreen 'No longer fullscreen' Fullscreen fullscreen
        add_change on-top 'No longer in front of all' 'In front of all' on-top
        add_change everywhere 'Only on this workspace' 'On every workspace' everywhere
        case $state in
        *'"rolled":true'*) printf 'Show all of it\t%s, unroll\n' "$use" ;;
        *) printf 'Only the title\t%s, roll\n' "$use" ;;
        esac
        printf 'Left half\t%s, fill left\nRight half\t%s, fill right\n' "$use" "$use"
        printf 'Move\t%s, move\nChange the size\t%s, resize\n' "$use" "$use"
        printf 'To the workspace on the left\t%s, workspace take previous\n' "$use"
        printf 'To the workspace on the right\t%s, workspace take next\n' "$use"
        printf 'To the next screen\t%s, screen take next\n' "$use"
    } > "$lines"
    choose Window ;;
desktop)
    {
        luminus get menu
        printf 'Programs\tlauncher\nTerminal\tterminal\nWindows\tmenu windows\n'
        printf 'Picture of the screen\tpicture\nPicture of a part\tpicture area\n'
        printf 'Show the desktop\tshow-desktop\nLock\tlock\nRead the settings again\treload\n'
        printf 'End Luminus\tmenu end\n'
    } > "$lines"
    choose Menu ;;
end)
    printf 'Stay here\tnone\nEnd Luminus and all programs\tend\n' > "$lines"
    choose 'End' ;;
windows)
    luminus get list | while IFS=$tab read -r id program title; do
        number=$((${number:-0} + 1))
        [ -z "$id" ] || printf '%s  %s  %s\tuse %s\n' "$number" "$program" "$title" "$id"
    done > "$lines"
    [ -s "$lines" ] || exit 0
    choose Windows ;;
*)
    sed -n '2,3s/^# //p' "$0" >&2
    exit 2 ;;
esac
