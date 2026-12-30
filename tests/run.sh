#!/bin/sh
# Compiles and runs every program in tests/programs, or in the FOLDER it is given (a library's own tests:
# `sh tests/run.sh ../def-phrase-lib/tests/programs`), and compares what it prints:
# NAME.out on standard output, NAME.err for a program that fails, NAME.in typed in,
# NAME.c lines that the C written for it must contain (after `not `, must not), NAME.words what `words` lists for it,
# NAME.read how `read` says its lines are read, NAME.check what `check` finds, NAME.proofs what `proofs` says,
# NAME.notes what the command `notes` of its library says, NAME.problems what `problems` says (a record for an editor).
# They run side by side, a part of them on each processor: `PARTS=1` runs them one after another.
# `SHARE=2/3` runs the second third of them: the rest is for other computers.
if [ -z "$PART" ]; then
    parts=${PARTS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu)}
    said=$(mktemp -d) && trap 'rm -rf "$said"' EXIT || exit 1
    share=${SHARE:-1/1}
    part=$(((${share%/*} - 1) * parts)) all=$((${share#*/} * parts)) last=$((${share%/*} * parts))
    while [ $part -lt $last ]; do
        { PART=$part PARTS=$all sh "$0" "$@" >"$said/$part" 2>&1 || echo "part $part ended with $?" >>"$said/failed"; } &
        part=$((part + 1))
    done
    wait
    cat "$said"/[0-9]* | grep -v '^[0-9]* programs, [0-9]* failed$'
    cat "$said"/[0-9]* | awk '/^[0-9]+ programs, [0-9]+ failed$/ { total += $1; failed += $3; ended++ }
        END { print total " programs, " failed " failed"; exit failed > 0 || ended != '"$parts"' }' && [ ! -f "$said/failed" ]
    exit
fi
compiler=$(cd "$(dirname "$0")/.." && pwd)/def-phrase
cd "${1:-$(dirname "$0")/programs}" || exit 1
export DEF_PHRASE_TEST_VALUE="hello from the environment"
unset DEF_PHRASE_TEST_MISSING
windows=
case $(uname -s) in *_NT*) windows=yes ;; esac # not in $(...): the shell of a Mac cannot read that
out=$(mktemp) err=$(mktemp)
trap 'rm -f "$out" "$err"' EXIT
total=0 failed=0 place=0
for program in *.def; do
    name=${program%.def}
    place=$((place + 1))
    [ $((place % PARTS)) = "$PART" ] || continue
    [ "$windows" ] && [ $name = parallel-own ] && continue # there, a part is not a process of its own
    total=$((total + 1))
    input=/dev/null
    [ -f "$name.in" ] && input=$name.in
    if [ -f "$name.words" ] && ! "$compiler" words "$program" | cmp -s - "$name.words"; then
        failed=$((failed + 1))
        echo "FAILED $name: words lists something else"
        continue
    fi
    if [ -f "$name.read" ] && ! "$compiler" read "$program" | cmp -s - "$name.read"; then
        failed=$((failed + 1))
        echo "FAILED $name: read says something else"
        continue
    fi
    if [ -f "$name.proofs" ] && ! "$compiler" proofs "$program" | cmp -s - "$name.proofs"; then
        failed=$((failed + 1))
        echo "FAILED $name: proofs says something else"
        continue
    fi
    if [ -f "$name.check" ] && ! "$compiler" check "$program" | cmp -s - "$name.check"; then
        failed=$((failed + 1))
        echo "FAILED $name: check says something else"
        continue
    fi
    if [ -f "$name.notes" ] && ! "$compiler" notes "$program" | cmp -s - "$name.notes"; then
        failed=$((failed + 1))
        echo "FAILED $name: a command of a library says something else"
        continue
    fi
    if [ -f "$name.problems" ] && ! "$compiler" problems "$program" | cmp -s - "$name.problems"; then
        failed=$((failed + 1))
        echo "FAILED $name: problems says something else"
        continue
    fi
    DEF_PHRASE_COUNT_OBJECTS=1 "$compiler" run "$program" <"$input" >"$out" 2>"$err"
    status=$?
    # how many proofs are left is said first: NAME.proofs is about those
    grep -q '^not proven: ' "$err" && { sed '1{/^not proven: /d;}' "$err" >"$out.err" && mv "$out.err" "$err"; }
    if [ -f "$name.err" ]; then
        [ $status = 1 ] && cmp -s "$err" "$name.err" && { [ ! -f "$name.out" ] || cmp -s "$out" "$name.out"; } && continue
    else
        # nothing on standard error but the count: every object was freed
        [ $status = 0 ] && cmp -s "$out" "$name.out" && [ "$(cat "$err")" = "objects left: 0" ] && {
            [ ! -f "$name.c" ] && continue
            "$compiler" c "$program" >"$out" 2>"$err"
            missing=0
            while IFS= read -r line; do
                case $line in
                'not '*) ! grep -qF -- "${line#not }" "$out" || { echo "$name: the C has: ${line#not }"; missing=1; } ;;
                *) grep -qF -- "$line" "$out" || { echo "$name: the C has no: $line"; missing=1; } ;;
                esac
            done <"$name.c"
            : >"$out"
            [ $missing = 0 ] && continue
        }
    fi
    failed=$((failed + 1))
    echo "FAILED $name (exit $status)"
    head -20 "$out" "$err"
done
[ $# = 0 ] && [ "$PART" = 0 ] || { echo "$total programs, $failed failed"; exit $((failed > 0)); }
# an app in a folder: a file below it uses a library at its top
total=$((total + 1))
[ "$(../../def-phrase run app 2>&1)" = top ] && ../../def-phrase read app/parts/part.def >/dev/null 2>&1 || { failed=$((failed + 1)); echo "FAILED app: a file below the app's top does not see it"; }
# what lines say while compiling is not kept when they read a file, which can change with no line changed
total=$((total + 1))
noted=
for each in one two; do printf $each >outside/note.txt; noted=$noted$(cd outside && ../../../def-phrase run kept.def 2>&1); done
rm -f outside/note.txt
[ "$(echo $noted)" = onetwo ] || { failed=$((failed + 1)); echo "FAILED outside: $noted"; }
# two started at once with nothing kept: each compiles the hooks, and neither takes the other's C away.
# This C compiler is slow the second time it is asked for the same hooks, so the first ends before it reads
cold=$(mktemp -d)
[ "$windows" ] || { # where a script is no program
total=$((total + 1))
cat >"$cold/slow-cc" <<'END'
#!/bin/sh
for last; do case $last in *.o.*[0-9]) name=${last##*/} name=${name%.o.*}; esac; done
[ -z "$name" ] || mkdir "${0%/*}/$name" 2>/dev/null || sleep 3
exec cc "$@"
END
chmod +x "$cold/slow-cc"
for each in 1 2; do
    CC="$cold/slow-cc" XDG_CACHE_HOME="$cold/cache" ../../def-phrase problems always.def >"$cold/said$each" 2>&1 || echo failed >>"$cold/said$each" &
done
wait
cat "$cold/said1" "$cold/said2" >"$out"
[ -s "$out" ] && { failed=$((failed + 1)); echo "FAILED two at once with nothing kept"; head -5 "$out"; }
}
# and with programs that have other hooks, started together a few times: all of them run
total=$((total + 1))
: >"$out"
for each in 1 2 3; do
    for name in always always clash-one clash-two; do
        { said=$(XDG_CACHE_HOME="$cold/cache$each" ../../def-phrase run $name.def 2>&1) || echo "$name: $said" >>"$out"; } &
    done
    wait
done
[ -s "$out" ] && { failed=$((failed + 1)); echo "FAILED started together with nothing kept:"; cat "$out"; }
rm -rf "$cold"
# the compiler that is started with the hooks is asked the same
total=$((total + 1))
cold=$(mktemp -d)
said=$(XDG_CACHE_HOME="$cold" ../../def-phrase problems --json always.def 2>&1)
[ "$said" = "[]" ] || { failed=$((failed + 1)); echo "FAILED problems --json with nothing kept: $said"; }
# and one file, wherever it is put and whatever its name, is the whole compiler
total=$((total + 1))
mkdir "$cold/else where"
cp ../../def-phrase "$cold/else where/dp"
said=$(XDG_CACHE_HOME="$cold/new" "$cold/else where/dp" run clash-one.def 2>&1)
[ "$said" = one ] || { failed=$((failed + 1)); echo "FAILED the compiler in another place: $said"; }
rm -rf "$cold"
# hooks of two files with one name for something: each program that uses one works, whichever ran before it, and one
# that uses both is told why it cannot
total=$((total + 1))
both=$(mktemp ./clash-both-XXXXXX.def 2>/dev/null || echo ./clash-both-$$.def)
printf 'tell one.\ntell two.\n\nresources\n    lib/grammar\n    lib/console\n    clash/one\n    clash/two\n' >"$both"
said=$(for each in one two one; do ../../def-phrase run clash-$each.def 2>&1; done; ../../def-phrase run "$both" 2>&1 | grep -c 'the hooks cannot be joined'; ../../def-phrase run clash-two.def 2>&1)
rm -f "$both"
[ "$said" = "one
two
one
1
two" ] || { failed=$((failed + 1)); echo "FAILED hooks with one name: $said"; }
echo "$total programs, $failed failed"
[ $failed = 0 ]
