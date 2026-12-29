#!/bin/sh
# Tries a compiler that was made to be downloaded (`make package`) as on a computer that never had one:
# `sh tests/ready.sh FILE`; `make check` tries the one that is here. It has def-phrase-lib beside this folder, as the other tests have.
compiler=$1
[ -f "$compiler" ] || { echo "write which compiler to try: sh tests/ready.sh FILE"; exit 2; }
compiler=$(cd "$(dirname "$compiler")" && pwd)/$(basename "$compiler")
cd "$(dirname "$0")/programs" || exit 2
kept=$(mktemp -d)
export XDG_CACHE_HOME="$kept"
failed=0
"$compiler" --version || failed=1
for name in always result name-or-phrase tried error-name-or-own-phrase; do
    if [ -f $name.err ]; then said=$name.err; else said=$name.out; fi
    "$compiler" run $name.def > "$kept/out" 2> "$kept/err"
    grep -v "the first use on this computer" "$kept/err" > "$kept/errors"
    if [ -f $name.err ]; then got=$kept/errors; else got=$kept/out; fi
    if cmp -s "$got" $said; then echo "ok      $name"; else echo "FAILED  $name"; cat "$kept/out" "$kept/err"; failed=$((failed + 1)); fi
done
rm -rf "$kept"
echo "a compiler to download: $failed failed"
[ $failed = 0 ]
