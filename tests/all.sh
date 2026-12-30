#!/bin/sh
# Every test of the compiler and of def-phrase-lib beside it, side by side: each says what it found when it is done,
# and one that fails stops no other. `all.sh programs packages` runs those alone, for more computers than one.
cd "$(dirname "$0")/.." || exit 1
chosen=${*:-programs library packages finds examples trusted}
said=$(mktemp -d) && trap 'rm -rf "$said"' EXIT || exit 1
(cd tests/programs && ../../def-phrase run always.def) || exit 1 # makes what all of them use, once
# start NAME COMMAND...
start() {
    name=$1
    shift
    case " $chosen " in *" $name "*) ;; *) return ;; esac
    {
        "$@" >"$said/$name" 2>&1 && how=passed || { how=FAILED; touch "$said/$name.failed"; }
        { echo "== $name: $how"; cat "$said/$name"; } >"$said/$name.whole"
        cat "$said/$name.whole"
    } &
}
start programs sh tests/run.sh
start library sh tests/run.sh ../def-phrase-lib/tests/programs
start packages sh tests/packages.sh
start finds sh tests/finds.sh
start examples python3 tests/examples.py
start trusted python3 tests/trusted.py
# not among those run without a name: every program again, stopped at a read or write outside its memory. Without
# `fortify`, which hides what `printf` reads
start memory env DEF_PHRASE_CFLAGS="-O1 -g -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -fsanitize=address,undefined -fno-sanitize-recover=all" \
    sh -c 'sh tests/run.sh; first=$?; sh tests/run.sh ../def-phrase-lib/tests/programs && [ $first = 0 ]'
wait
! ls "$said"/*.failed >/dev/null 2>&1
