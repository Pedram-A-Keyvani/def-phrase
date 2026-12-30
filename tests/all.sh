#!/bin/sh
# Every test of the compiler and of def-phrase-lib beside it, side by side: each says what it found when it is done,
# and one that fails stops no other.
cd "$(dirname "$0")/.." || exit 1
said=$(mktemp -d) && trap 'rm -rf "$said"' EXIT || exit 1
(cd tests/programs && ../../def-phrase run always.def) || exit 1 # makes what all of them use, once
# start NAME COMMAND...
start() {
    name=$1
    shift
    {
        "$@" >"$said/$name" 2>&1 && how=passed || { how=FAILED; touch "$said/$name.failed"; }
        { echo "== $name: $how"; cat "$said/$name"; } >"$said/$name.whole"
        cat "$said/$name.whole"
    } &
}
start programs sh tests/run.sh
start library sh tests/run.sh ../def-phrase-lib/tests/programs
start packages sh tests/libs.sh
start examples python3 tests/examples.py
start trusted python3 tests/trusted.py
wait
! ls "$said"/*.failed >/dev/null 2>&1
