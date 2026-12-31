#!/bin/sh
# Refuses programs and libraries that make it easy to use a mistake in them: hard.sh <file>...
# Each one has its table of functions read-only from the start and no stack that can run. A program can lie anywhere in
# memory, and notices when something is written over its stack or behind the end of a text. So does what draws for it.
set -eu
wrong=0
lacks() { echo "$file $1" >&2; wrong=1; }
for file; do
    kind=$(LC_ALL=C readelf --file-header "$file" | sed -n 's/^ *Type: *\([A-Z]*\).*/\1/p')
    parts=$(LC_ALL=C readelf --wide --program-headers "$file")
    needs=$(LC_ALL=C readelf --wide --dynamic "$file")
    names=$(LC_ALL=C readelf --wide --dyn-syms "$file")
    [ "$kind" = DYN ] || lacks "always lies at the same place in memory"
    case $parts in *GNU_RELRO*) ;; *) lacks "has a table of functions that stays open" ;; esac
    case $needs in *BIND_NOW* | *"Flags: NOW"*) ;; *) lacks "looks for functions only when it needs them" ;; esac
    ! echo "$parts" | grep -q 'GNU_STACK.* RWE ' || lacks "has a stack that can run"
    # A small library has nothing in it that this looks at.
    case ${file##*/} in luminus* | libwlroots* | libscenefx*) ;; *) continue ;; esac
    case $names in *__stack_chk_fail*) ;; *) lacks "does not look at its stack" ;; esac
    case $names in *printf_chk*) ;; *) lacks "does not look at the length of texts" ;; esac
done
exit $wrong
