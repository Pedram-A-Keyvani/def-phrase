#!/bin/sh
# Every test of the compiler, side by side: each says what it found when it is done, and one that fails stops no other.
# `all.sh programs packages` runs those alone, for more computers than one. No library is needed: they are told in tests/tiny.
cd "$(dirname "$0")/.." || exit 1
chosen=${*:-programs packages pages ready}
said=$(mktemp -d) && trap 'rm -rf "$said"' EXIT || exit 1
(cd tests/programs && ../../def-phrase run always.def) || exit 1 # makes what all of them use, once
. tests/start.sh
start programs sh tests/run.sh
start packages sh tests/packages.sh
start pages python3 tests/pages.py
start ready sh tests/ready.sh def-phrase
# not among those run without a name: every program again, stopped at a read or write outside its memory
start memory sh tests/memory.sh
wait
! ls "$said"/*.failed >/dev/null 2>&1
