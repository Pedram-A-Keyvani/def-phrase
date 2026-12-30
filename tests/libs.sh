#!/bin/sh
# Packages and chapters: new, add, remove, install and list, with git repositories made here. A copy of
# def-phrase-lib stands in for github.com/Pedram-A-Keyvani/def-phrase-lib.
cd "$(dirname "$0")" || exit 1
compiler=$(cd .. && pwd)/def-phrase
# a folder's own path, not one through a link, as /var is on a Mac; `C:/...` on Windows
path_of() { (cd "$1" && { pwd -W 2>/dev/null || pwd -P; }); }
programs=$(path_of programs)
lib=$(path_of ../../def-phrase-lib)
t=$(mktemp -d) && t=$(path_of "$t") || exit 1
trap 'rm -rf "$t"' EXIT
export DEF_PHRASE_PKG="$t/cache" GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test@example.invalid \
    GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test@example.invalid \
    GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0="url.$t/git/.insteadOf" GIT_CONFIG_VALUE_0="https://"
cd "$t" || exit 1
export MSYS2_ARG_CONV_EXCL=* MSYS2_ENV_CONV_EXCL=GIT_CONFIG # on Windows, its shell would take a / in what is asked for a path
total=0 failed=0
# check NAME TEXT COMMAND...: what the command prints must hold TEXT
check() {
    name=$1 expected=$2
    shift 2
    total=$((total + 1))
    said=$("$@" 2>&1)
    case $said in *"$expected"*) ;; *) failed=$((failed + 1)); printf 'FAILED %s:\n%s\n' "$name" "$said" ;; esac
}
# publish REPOSITORY VERSION: commits what is in it and tags it
publish() { git -C "$1" add -A && git -C "$1" commit -qm "$2" && git -C "$1" tag -f "$2" >/dev/null; }
repo() { mkdir -p "git/$1.git" && git -C "git/$1.git" init -q; }
LIB=github.com/Pedram-A-Keyvani/def-phrase-lib
# publish_chapter REPOSITORY CHAPTER VERSION: commits what is there and tags the chapter
publish_chapter() { git -C "$1" add -A && git -C "$1" commit -q --allow-empty -m "$2 $3" && git -C "$1" tag -f "$2/$3" >/dev/null; }

mkdir -p "git/github.com/Pedram-A-Keyvani"
cp -r "$lib" "git/$LIB.git" && rm -rf "git/$LIB.git/.git"
git -C "git/$LIB.git" init -q && git -C "git/$LIB.git" add -A && git -C "git/$LIB.git" commit -qm first
chapters=$(cd "$lib" && ls -d */ | tr -d / | grep -vx tests)
for chapter in $chapters; do git -C "git/$LIB.git" tag "$chapter/v0.1.0"; done
from_lib() { printf 'lib from %s\n' $LIB; for each; do printf '    %s v0.1.0\n' "$each"; done; }

# two packages without chapters, one that needs the other
repo example.test/base
from_lib grammar > git/example.test/base.git/package.txt
printf 'def a side\n    "side".\n\nresources\n    lib/grammar\n' > git/example.test/base.git/side.def
publish git/example.test/base.git v1.0.0
repo example.test/shapes
{ from_lib grammar joined; echo 'base from example.test/base v1.0.0'; } > git/example.test/shapes.git/package.txt
printf 'def a square\n    "square " a side.\n\nresources\n    lib/grammar\n    lib/joined\n    base/side\n' > git/example.test/shapes.git/flat.def
publish git/example.test/shapes.git v1.0.0

check new "$LIB" "$compiler" new app
check new-files "Hello world!" "$compiler" run app
check new-sum "$LIB console/v0.1.0" cat app/package.sum
check new-start "start app.def

lib from $LIB
    grammar  v0.1.0
    console  v0.1.0" cat app/package.txt
check run-here "Hello world!" sh -c 'cd app && "$0" run' "$compiler"
check list-here "$LIB/console	v0.1.0" sh -c 'cd app && "$0" list' "$compiler"
check no-start "has no \`start FILE\` line" sh -c 'mkdir -p nostart && printf "// nothing\n" > nostart/package.txt && "$0" run nostart' "$compiler"
printf 'say a square.\n\nresources\n    lib/grammar\n    lib/console\n    shapes/flat\n' > app/app.def
check not-listed "is its package in package.txt" "$compiler" run app
check add "example.test/shapes v1.0.0" "$compiler" add app example.test/shapes
check runs "square side" "$compiler" run app
check list "example.test/base	v1.0.0" "$compiler" list app
check sum "example.test/base v1.0.0" cat app/package.sum

# a newer version of a package, asked for by the app: the highest wins
printf 'def a side\n    "edge".\n\nresources\n    lib/grammar\n' > git/example.test/base.git/side.def
publish git/example.test/base.git v1.2.0
check newest "example.test/base v1.2.0" "$compiler" add app example.test/base
check newest-runs "square edge" "$compiler" run app
check shapes-same "example.test/shapes	v1.0.0" "$compiler" list app

# everything again, with nothing kept
rm -rf cache
check not-installed "is not installed: run \`def-phrase install $t/app\` to fetch it" "$compiler" run app
check install "example.test/base v1.2.0" "$compiler" install app
check installed-runs "square edge" "$compiler" run app

# a tag that was moved
rm -rf cache
printf 'x\n' > git/example.test/base.git/extra.txt && git -C git/example.test/base.git add -A && git -C git/example.test/base.git commit -q -m more && git -C git/example.test/base.git tag -f v1.2.0 >/dev/null
check moved "its tag was moved" "$compiler" install app
git -C git/example.test/base.git tag -f v1.2.0 HEAD~1 >/dev/null
check back "packages" "$compiler" install app

check no-package "git could not reach" "$compiler" add app example.test/nothing
check bad-address "is not a package address" "$compiler" add app "ext::sh -c touch% x"
check bad-version "is not a version" "$compiler" add app example.test/base@main
check no-tag "has no tag v9.0.0" "$compiler" add app example.test/base@v9.0.0
check raised "base is now v1.2.0: example.test/shapes v2.0.0 needs it" sh -c '
    sed -i.was "s/base v1.0.0/base v1.2.0/" git/example.test/shapes.git/package.txt && rm git/example.test/shapes.git/package.txt.was
    git -C git/example.test/shapes.git commit -qam two && git -C git/example.test/shapes.git tag v2.0.0
    "$0" add app example.test/base@v1.0.0 && "$0" add app example.test/shapes' "$compiler"
check raised-line "base from example.test/base v1.2.0" cat app/package.txt
check remove "removed example.test/shapes" "$compiler" remove app example.test/shapes
check removed-gone "there is no library" "$compiler" run app
check sum-shrinks "none" sh -c 'grep -q shapes app/package.sum || echo none'
check not-needed "needs no example.test/shapes" "$compiler" remove app example.test/shapes

# a book: chapters in one repository, each with versions of its own
book=git/example.test/book.git
repo example.test/book
mkdir $book/cards $book/deck $book/other
from_lib grammar joined > $book/package.txt
printf 'def a card\n    "card one".\n\nresources\n    lib/grammar\n' > $book/cards/cards.def
printf 'def a deck\n    "deck of " a card.\n\nresources\n    lib/grammar\n    lib/joined\n    cards\n' > $book/deck/deck.def
printf 'def another\n    "other".\n\nstatement remark WORDS\n    hook line\n        return;\n\nresources\n    lib/grammar\n' > $book/other/other.def
publish_chapter $book cards v0.1.0
publish_chapter $book deck v0.1.0
publish_chapter $book other v0.3.0
"$compiler" new reader >/dev/null 2>&1
printf 'say a deck.\n\nresources\n    lib/grammar\n    lib/console\n    book/deck\n' > reader/reader.def
check book-whole "has chapters, each with versions of its own: say which one, as example.test/book/CHAPTER. They are cards, deck, other" "$compiler" add reader example.test/book
check chapter-none "has no chapter dek with a version; its chapters are cards, deck, other" "$compiler" add reader example.test/book/dek
check chapter-add "example.test/book/deck v0.1.0" "$compiler" add reader example.test/book/deck
check chapter-listed "book from example.test/book
    deck  v0.1.0" cat reader/package.txt
check chapter-brings "example.test/book/cards	v0.1.0" "$compiler" list reader
check chapter-runs "deck of card one" "$compiler" run reader
# what a chapter uses is its own business: the app does not see it, and lists what it uses itself
printf 'say a card.\n\nresources\n    lib/grammar\n    lib/console\n    book/cards\n' > reader/reader.def
check chapter-not-listed "book/cards is not listed in package.txt: \`def-phrase add $t/reader book/cards\` adds its latest version" "$compiler" run reader
printf 'say another.\n\nresources\n    lib/grammar\n    lib/console\n    book/none\n' > reader/reader.def
check chapter-unknown "example.test/book has no chapter none; its chapters are" "$compiler" run reader
printf 'remark this.\n\nresources\n    lib/grammar\n    lib/console\n    book/deck\n' > reader/reader.def
check chapter-statement "\`remark\` is a statement of book/other, which this file does not use: it needs the resource \`book/other\`" "$compiler" run reader
# a new version of one chapter leaves the others as they are
printf 'def a card\n    "card two".\n\nresources\n    lib/grammar\n' > $book/cards/cards.def
publish_chapter $book cards v0.2.0
printf 'say a deck.\n\nresources\n    lib/grammar\n    lib/console\n    book/deck\n' > reader/reader.def
check chapter-same "deck of card one" sh -c '"$0" install reader >/dev/null && "$0" run reader' "$compiler"
check chapter-newer "deck of card two" sh -c '"$0" add reader book/cards >/dev/null && "$0" run reader' "$compiler"
check chapter-column "    deck   v0.1.0
    cards  v0.2.0" cat reader/package.txt
check chapter-old "book/cards v0.1.0" "$compiler" add reader book/cards@v0.1.0
publish_chapter $book deck v0.2.0
check chapter-raised "book/cards is now v0.2.0: example.test/book/deck v0.2.0 needs it" "$compiler" add reader book/deck
check chapter-remove "removed book/deck" "$compiler" remove reader book/deck
"$compiler" remove reader book/cards >/dev/null 2>&1
check book-gone "none" sh -c 'grep -q book reader/package.txt || echo none'
# a chapter that uses one with no version yet
mkdir $book/early $book/late
printf 'def early\n    1.\n\nresources\n    lib/grammar\n' > $book/early/early.def
printf 'def late\n    early.\n\nresources\n    lib/grammar\n    early\n' > $book/late/late.def
publish_chapter $book late v0.1.0
check chapter-untagged "uses early, which had no version by then: tag it first, as early/v0.1.0" "$compiler" add reader example.test/book/late

# another app of the same repository: its chapters are used as they are, with the versions of what they use
mkdir -p beside/parts
{ echo 'start beside.def'; from_lib grammar joined; } > beside/package.txt
printf 'def a gizmo\n    "gizmo " 1.\n\nresources\n    lib/grammar\n    lib/joined\n' > beside/parts/parts.def
printf 'say a gizmo.\n\nresources\n    lib/grammar\n    lib/console\n    near/parts\n' > reader/reader.def
printf 'near from ../beside\n' >> reader/package.txt
check beside-runs "gizmo 1" sh -c '"$0" install reader >/dev/null && "$0" run reader' "$compiler"
check beside-find "a gizmo   " "$compiler" find "a gizmo" reader
check beside-add "its chapters are there, with nothing to add or remove" "$compiler" add reader near/parts
check beside-none "there is no folder" sh -c 'mkdir -p far && printf "near from ../nowhere\n" > far/package.txt && "$0" list far' "$compiler"

# names are the app's: a name is used once, `--as` chooses one
mkdir -p twice old
check line-old "line 1: a line is" sh -c 'printf "needs example.test/shapes v1.0.0 as shapes\n" > old/package.txt && "$0" list old' "$compiler"
check line-under "a line is a chapter of it and its version" sh -c 'printf "book from example.test/book\n    cards\n" > old/package.txt && "$0" list old' "$compiler"
check name-twice "is the name of" sh -c 'printf "x from example.test/shapes v1.0.0\nx from example.test/base v1.0.0\n" > twice/package.txt && "$0" list twice' "$compiler"
check add-as "geometry from example.test/shapes v1.0.0" sh -c '"$0" add app example.test/shapes --as geometry >/dev/null 2>&1; "$0" add app example.test/shapes@v1.0.0 >/dev/null 2>&1; cat app/package.txt' "$compiler"
# a file is read where there is no package.txt over it: a package that needs nothing
mkdir -p git/example.test/nolib.git/.git
cp "$lib/math/math.def" git/example.test/nolib.git
printf 'language plain\n    hook define WORD\n        WORD["reads"] is "nothing".\n' > git/example.test/nolib.git/plain.def
total=$((total + 1))
"$compiler" problems "git/example.test/nolib.git/plain.def" >/dev/null 2>&1 || { failed=$((failed + 1)); echo "FAILED problems of a file in a package with no package.txt"; }
check "an app still needs its package.txt" "def-phrase new" "$compiler" run "git/example.test/nolib.git/math.def"
"$compiler" new finder >/dev/null 2>&1
# a chapter the app does not list is found too, and named as the app would name it
check find-unlisted "resource lib/random" "$compiler" find "a random number between 1 and 6" finder
{ printf 'start finder.def\n\n'; from_lib $chapters; } | grep -v starter > finder/package.txt
check install-all "$(echo "$chapters" | grep -vc starter) packages" "$compiler" install finder
# `def-phrase find` writes the line for a request, each step of it, and the resource it needs
check find-line "Say the largest of numbers" "$compiler" find "say the largest of the numbers" finder
check find-steps "Add 3 to list" "$compiler" find "add 3 to the list and then say the sum of it" finder
check find-question "    Say \"too big\"" "$compiler" find "if the price is more than 10, show too big" finder
check find-line-before "    It did not work?" "$compiler" find "if it did not work, show too bad" finder
check plan-line-before "It did not work?" "$compiler" plan "say 5 / 0. if it did not work, say sorry" finder
check find-use "resource lib/math" "$compiler" find "round the price to 2 places" finder
check find-number-words "Number rounded to 2 places" "$compiler" find "round a number to two decimal places" finder
check find-not-less ">= 0" "$compiler" find "a number is not less than zero" finder
# a sentence that is still being written stops only who reads it: the finder and the list of words go on
printf 'Total is 0. say the\n\ndef half N\n    N / (2\n\nresources\n    lib/grammar\n    lib/math\n' > finder/typed.def
check find-half-typed "price rounded to 2 places" "$compiler" find "round the price to 2 places" finder/typed.def
check words-half-typed "half N" "$compiler" words finder/typed.def
check problems-half-typed "a \`(\` without its \`)\`" "$compiler" problems finder/typed.def
# a long request: each part's phrases, and none for a word of it alone
check find-parts 'phrases for "ask for a bill amount"' "$compiler" find "ask for a bill amount and tip percentage, and split between people" finder
check find-parts-alone "no split by" sh -c '"$0" find "ask for a bill amount and split between people" finder | grep -q "split by" && echo "split by listed" || echo "no split by"' "$compiler"
# a place no word fills keeps its name, and little words between a phrase's words are passed
check find-blank "Write books to file PATH" "$compiler" find "save the books to a file" finder
check find-moved-not-value "lines of file PATH" "$compiler" find "read the lines of the file" finder
# a command the kernel does not know goes to the language that reads the program's lines
check language-command "lines of file PATH" "$compiler" find "the lines of a file" finder
# a plan's line that reads already is written as it is; a `.` in a text ends no sentence; a line whose brackets are not in pairs is none
check plan-as-written "Say (2 + 3) squared" "$compiler" plan "say (2 + 3) squared" finder
check plan-quoted-dot 'Say "the end.".' "$compiler" plan 'say "the end."' finder
check plan-unpaired "no unpaired line" sh -c '"$0" plan "say square root of ((9 minus 5) squared plus 9)" finder | grep -q "^Say (square" && echo "unpaired line written" || echo "no unpaired line"' "$compiler"
# a line that reads, said in words, is written as a formula too, with the resource it needs
check find-formula "Say √(dx² + dy²)" "$compiler" find "say the square root of (dx squared + dy squared)" finder
check find-formula-use "resource lib/formulas" "$compiler" find "total is (a + b) * c squared" finder
check find-formula-groups "(a + b) × c²" "$compiler" find "total is (a + b) * c squared" finder
check find-formula-none "no write" sh -c '"$0" find "say a / b" finder | grep -q "^write:" && echo "write listed" || echo "no write"' "$compiler"
# find reads what a word does too: its comment, and words that mean the same
check find-meaning "the largest of NUMBERS" "$compiler" find "biggest number in a list" finder
check find-meaning-no-rewrite "no write" sh -c '"$0" find "biggest number in a list" finder | grep -q "^write:" && echo "write listed" || echo "no write"' "$compiler"
check find-how-many "the length of TEXT" "$compiler" find "how many letters" finder
check find-synonym "TEXT in upper case" "$compiler" find "make text uppercase" finder
# a synonym of a phrase's word fits the phrase, in a line, in its phrases, and in a plan
check find-object "Beta is a new table" "$compiler" find "beta is an empty object" finder
check find-object-phrases "a new table" "$compiler" find "an empty object" finder
check find-object-map "Beta is a new table" "$compiler" find "beta is an empty map" finder
check find-object-collection "Beta is an empty list" "$compiler" find "beta is an empty collection" finder
check plan-object-collection "Beta is an empty list" "$compiler" plan "beta is an empty collection" finder
check find-object-string "Beta is an empty text" "$compiler" find "beta is an empty string" finder
check find-object-not-short "no empty rewrite" sh -c '"$0" find "beta is an empty object" finder | grep -q "^    Beta is empty" && echo "empty rewrite offered" || echo "no empty rewrite"' "$compiler"
check plan-object "Beta is a new table" "$compiler" plan "beta is an empty object" finder
check plan-object-json "Beta is a new table" sh -c '"$0" plan --json "beta is an empty object" finder | python3 -c "import json, sys; d = json.load(sys.stdin); print(\" \".join(l[\"line\"] for s in d[\"steps\"] for l in s[\"lines\"]))"' "$compiler"
# for an editor or a program: find and problems as JSON
check find-json "ok" sh -c '"$0" find --json "biggest number in a list" finder | python3 -c "import json, sys; d = json.load(sys.stdin); assert d[\"query\"] == \"biggest number in a list\" and d[\"write\"] == []; assert any(p[\"phrase\"] == \"the largest of NUMBERS\" and p[\"use\"] == \"lib/lists\" for part in d[\"parts\"] for p in part[\"phrases\"]); print(\"ok\")"' "$compiler"
check find-json-none '"parts": []' "$compiler" find --json "zzzz qqqq" finder
# the standard find index of each library package: aliases enrich find, and `index --write` keeps them
check find-index-file "text of file PATH" "$compiler" find "open a file" finder
check index-write "wrote" "$compiler" index --write finder
check find-index-kept "text of file PATH" "$compiler" find "open a file" finder
check plan-index-json "text of file PATH" "$compiler" plan --json "open a file" finder
cp -r "$lib" badlib && rm -rf badlib/.git
mkdir -p badapp
{ printf 'start bad.def\n'; from_lib grammar console math; printf 'replace %s => ../badlib\n' "$LIB"; } > badapp/package.txt
printf 'say 1.\n\nresources\n    lib/grammar\n    lib/console\n' > badapp/bad.def
python3 -c 'import os, time; os.utime("badlib/math/math.def", (time.time() + 10,) * 2)'
check find-index-stale "is older than" "$compiler" find "open a file" badapp
touch badlib/math/math.def
check index-rewrite "wrote" "$compiler" index --write badapp
printf '\nphrase not a phrase of lib\n' >> badlib/math/find.index
check find-index-mismatch "is not a phrase" "$compiler" find "open a file" badapp
rm badlib/math/find.index
check find-index-missing "has no find index" "$compiler" find "open a file" badapp
printf 'say larjest of [1, 2].\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > finder/wrong.def
check problems-json "ok" sh -c '"$0" problems --json finder/wrong.def | python3 -c "import json, sys; d = json.load(sys.stdin)[0]; print(\"ok\" if (d[\"line\"], d[\"column\"], d[\"letters\"]) == (1, 5, 7) else d)"' "$compiler"
check problems-json-none "[]" "$compiler" problems --json finder/finder.def
# a def whose places are in small letters: its line and body written with them in capitals, quoted text as it is
printf 'def gap between low and high\n    say "low is " low.\n    high - low.\n\nsay gap between 1 and 4.\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > finder/places.def
check problems-rewrites "ok" sh -c '"$0" problems --json finder/places.def | python3 -c "import json, sys; d = json.load(sys.stdin)[0]; print(\"ok\" if [(r[\"line\"], r[\"text\"]) for r in d[\"rewrites\"]] == [(1, \"def gap between LOW and HIGH\"), (2, \"say \\\"low is \\\" LOW.\"), (3, \"HIGH - LOW.\")] else d)"' "$compiler"
check problems-rewrites-none '"rewrites": []' "$compiler" problems --json finder/wrong.def
# `def-phrase plan` drafts a program from a plan: a step to a sentence or a line, `it` and `them` the last
# value named, a line indented under another a part of it; the lines say what they do, so only a step no
# phrase says is left as a comment
check plan-step "Bmi is weight / height squared" "$compiler" plan "ask for the height and the weight. the bmi is the weight divided by the height squared" finder
check plan-tried-lines "Say total" sh -c '"$0" plan "set total to 0
repeat 3 times, add 5 to the total
say the total" finder | grep "^Say"' "$compiler"
check plan-them "Say the largest of numbers" "$compiler" plan "ask for a list of numbers. say the largest of them" finder
check plan-under "    Say count * 2" "$compiler" plan "for each count in 1 to 10
    say the count times 2" finder
check plan-otherwise "If bmi > 25" "$compiler" plan "ask for bmi. if the bmi is more than 25, say too heavy. otherwise say fine" finder
# what a program's language can do, and where to start
check help-plan "plan [--json] \"PLAN\" [PROGRAM]" "$compiler" help finder
# for a model: the kernel's page, how the language reads, then every phrase with the kinds it takes
check index-kernel "# The kernel" "$compiler" index --kernel finder
check index-no-kernel "0" sh -c '"$0" index --models finder | grep -c "^# The kernel"; :' "$compiler"
check index-models "# Writing def-phrase" "$compiler" index --models finder
# each request the page for models answers is a program that runs
check models-requests "0 failed" sh -c 'n=0 bad=0; for i in 1 2 3 4; do awk -v i="$i" "/^\`\`\`def\$/ { k++; on = (k == i); next } /^\`\`\`\$/ { on = 0 } on" "$1/grammar/def/MODELS.md" > finder/request.def; n=$((n + 1)); [ -s finder/request.def ] && "$0" problems finder/request.def >/dev/null 2>&1 || bad=$((bad + 1)); done; echo "$n requests, $bad failed"' "$compiler" "$lib"
# the app the page shows is one that is finished: it runs, `check` finds nothing in it, and all of it is proven
mkdir -p dinner/bill
{ printf 'start dinner.def\n\n'; sed 1,2d finder/package.txt; } > dinner/package.txt
page_block() { awk -v after="$1" 'index($0, after) == 1 { seen = 1 } /^```/ { if (on) exit; if (seen) { on = 1; next } } on' "$lib/grammar/def/MODELS.md"; }
page_block 'The story, `dinner.def`' > dinner/dinner.def
page_block 'The chapter, `bill/bill.def`' > dinner/bill/bill.def
"$compiler" install dinner >/dev/null 2>&1
check models-app "Each pays 13.75" sh -c 'printf "50\n4\n" | "$0" run dinner' "$compiler"
check models-app-check "0 findings" "$compiler" check dinner
check models-app-proofs "all proven" "$compiler" proofs dinner
# a word told in the story of an app, with nothing said of it
printf 'def twice AMOUNT\n    AMOUNT * 2.\n\nsay twice 2.\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > dinner/dinner.def
check check-story "told in the story" "$compiler" check dinner
check check-comment "has no comment over it" "$compiler" check dinner
check proofs-none "no def here says what it proves" "$compiler" proofs dinner
check index-kinds "  given value, value, gives bool" "$compiler" index --models finder
check new-next "def-phrase help" "$compiler" new helped
check plan-hint "\`def-phrase plan \"...\"\` writes it as phrases" sh -c 'printf "x is 3 4 5 6.\n\nresources\n    lib/grammar\n    lib/console\n    lib/forms\n" > finder/hint.def; "$0" run finder/hint.def' "$compiler"
check plan-quiet "no comment" sh -c '"$0" plan "set total to 0. say the total" finder | grep -q "---" && echo commented || echo "no comment"' "$compiler"
check plan-none "def keep NUMBERS that are odd
    describe how you want to keep numbers that are odd" "$compiler" plan "ask for a list of numbers. keep the numbers that are odd" finder
# what no phrase says is a new word, its body what is left to describe: the draft tells so until it is
check plan-reads "has only a comment under it" sh -c '{ printf "resources\n    lib/grammar\n    lib/console\n"; "$0" plan "ask for a number. keep the numbers that are odd. say the number" finder; } > finder/drafted.def && echo 4 | "$0" run finder/drafted.def 2>&1' "$compiler"
check plan-json "ok" sh -c '"$0" plan --json "set total to 0. say the total" finder | python3 -c "import json, sys; d = json.load(sys.stdin); print(\"ok\" if [l[\"line\"] for s in d[\"steps\"] for l in s[\"lines\"]] == [\"Total is 0.\", \"Say total.\"] else d)"' "$compiler"
check plan-reads "reads" sh -c '{ printf "resources\n    lib/grammar\n    lib/console\n"; "$0" plan "ask for the height and the weight. the bmi is the weight divided by the height squared. say the bmi rounded to 1 place. if the bmi is more than 25, say too heavy. otherwise say fine" finder; } > finder/planned.def && "$0" problems finder/planned.def && echo reads' "$compiler"
# a request said as one says it: its clauses are steps, the values it gives are asked for, a remark
# stays a comment, and a step no phrase says gets a new word, its places the names so far, written over
# the program with what is left to describe as its body
check plan-request "Ask for height.
Ask for weight." "$compiler" plan "i give two inputs, one is the height and the other one is the weight, and i want you to calculate the BMI and the numbers are in SI" finder
check plan-new-word "def BMI of HEIGHT and WEIGHT
        BMI is a word.
    describe how you want to calculate BMI
    --------------------------------------

Ask for height.
Ask for weight.
Bmi is BMI of height and weight." "$compiler" plan "i give two inputs, one is the height and the other one is the weight, and i want you to calculate the BMI" finder
# a value worked out that no step after uses is said: calculating it is asking to see it
check plan-says-result "Bmi is BMI of height and weight.
Say \"The BMI is: \" bmi." "$compiler" plan "i give two inputs, one is the height and the other one is the weight, and i want you to calculate the BMI. the numbers are in SI" finder
check plan-remark "the numbers are in SI
this says how the values are: it stays a comment" "$compiler" plan "ask for a number. the numbers are in SI" finder
check plan-as "Bmi is weight / height squared.
Say bmi." "$compiler" plan "the user enters the height and the weight, then calculate the bmi as the weight divided by the height squared and say it" finder
check plan-list "Say the count of numbers" "$compiler" plan "ask for a list of numbers. say the sum, the count, and the largest of them" finder
# a plan under a def's line is its body: its places are the def's, and its last value is what it gives
check plan-def "def the bmi of HEIGHT and WEIGHT
    WEIGHT / HEIGHT squared" "$compiler" plan "def the bmi of HEIGHT and WEIGHT
    the weight divided by the height squared" finder
# a program with a def whose body is still a plan, only a comment, is read without it
printf 'def the bmi of HEIGHT and WEIGHT\n    the weight divided by the height squared\n    ---\n\nsay 1.\n\nresources\n    lib/grammar\n    lib/console\n' > finder/planned.def
check plan-planned-def "WEIGHT / HEIGHT squared" "$compiler" plan "def the bmi of HEIGHT and WEIGHT
    the weight divided by the height squared" finder/planned.def
# a program is built when all of it is proven, and runs as it is: what is not shown is asked, and how many are left is said
printf 'def half of N by M\n    N / M.\n\nsay half of 4 by 2.\n\nresources\n    lib/grammar\n    lib/console\n    lib/math\n' > finder/open.def
check build-open "line 1: half of N by M
    line 2: \`N / M\` needs \`not (M = 0)\`, and nothing before it shows that
not proven: 1
a program is built when all of it is proven; \`def-phrase run finder/open.def\` runs it as it is" "$compiler" build finder/open.def finder/open
check run-open "not proven: 1, as \`def-phrase proofs finder/open.def\` shows
2" "$compiler" run finder/open.def
sed 's|^def half.*|&\n        M > 0|' finder/open.def | sed 's|    lib/math|&\n    lib/comparison|' > finder/shut.def
check build-shut "2" sh -c '"$0" build finder/shut.def finder/shut && finder/shut' "$compiler"
# `def-phrase describe LINE`: a draft of the comment over a def, a line for each of its lines; a sign is
# said as its comment says it, the lines under one indented under it, and the last says what it gives
printf 'def twice N\n    N * 2.\n\ndef the size of N\n    if N > 9:\n        say "big".\n    otherwise:\n        say "small".\n    N - 1.\n\nsay twice (the size of 3).\n\nresources\n    lib/grammar\n    lib/forms\n    lib/console\n    lib/math\n    lib/comparison\n' > finder/described.def
check describe-sign "gives N times 2
---------------" "$compiler" describe 1 finder/described.def
check describe-blocks "if N is more than 9
    say \"big\"
otherwise
    say \"small\"
gives N minus 1
-------------------" "$compiler" describe 4 finder/described.def
check describe-json "ok" sh -c '"$0" describe --json 4 finder/described.def | python3 -c "import json, sys; d = json.load(sys.stdin); print(\"ok\" if d[\"phrase\"] == \"the size of N\" and [(s[\"depth\"], s[\"line\"]) for s in d[\"steps\"]] == [(0, 5), (1, 6), (0, 5), (1, 8), (0, 9)] else d)"' "$compiler"
check describe-none "no word is defined at line 2 of" "$compiler" describe 2 finder/described.def
check describe-c "is not written in def-phrase: say what it does yourself" "$compiler" describe "$(grep -n '^machine A / B' "$lib/math/math.def" | cut -d: -f1)" "$lib/math/math.def"
# a def that gives one of a few values says them, in the order its place reaches them, with an example
printf 'def verdict for BMI\n    finish with "underweight" when BMI < 18.5.\n    finish with "overweight" when 25 <= BMI.\n    "healthy".\n\nsay verdict for 22.\n\nresources\n    lib/grammar\n    lib/forms\n    lib/console\n    lib/comparison\n' > finder/verdict.def
check describe-gives '"underweight", "healthy" or "overweight" for a BMI.
Example: verdict for 22
         → "healthy"
---------------------------------------------------' "$compiler" describe 1 finder/verdict.def
check describe-gives-runs "healthy" "$compiler" run finder/verdict.def
check help-describe "describe [--json] LINE [PROGRAM]" "$compiler" help finder
check no-command "there is no command \`def-phrase hello\`: the language def, which reads this program, has none" "$compiler" hello finder
# a def whose last line calls a def made after it gives what that def gives, not nothing too
check kinds-later "outer (int)  gives bool" "$compiler" kinds "$programs/kinds-later.def"
# a def that surely finishes on a line gives nothing of the lines below it
check kinds-finish "whole (int)  gives int" "$compiler" kinds "$programs/kinds-finish.def"
# a chapter with a folder for each part, however deep: its name brings all of them, and a part finds another by its name
mkdir -p $book/house/walls $book/house/roof/tiles $book/house/yard
printf 'def a wall\n    "wall".\n\nresources\n    lib/grammar\n' > $book/house/walls/walls.def
printf 'def a tile\n    "tile on " a wall.\n\nresources\n    lib/grammar\n    lib/joined\n    walls\n' > $book/house/roof/tiles/tiles.def
printf 'def a roof\n    "roof of " a tile.\n\nresources\n    lib/grammar\n    lib/joined\n    tiles\n' > $book/house/roof/roof.def
printf 'def a wall\n    "another".\n\nresources\n    lib/grammar\n' > $book/house/yard/fence.def # no part: it has no yard.def
publish_chapter $book house v0.1.0
"$compiler" new parts >/dev/null 2>&1
printf 'say a roof.\nsay a wall.\n\nresources\n    lib/grammar\n    lib/console\n    book/house\n' > parts/parts.def
check parts-add "example.test/book/house v0.1.0" "$compiler" add parts example.test/book/house
check parts-run "roof of tile on wall
wall" "$compiler" run parts
printf 'say a roof.\n\nresources\n    lib/grammar\n    lib/console\n    book/house/roof\n' > parts/parts.def
check parts-one "roof of tile on wall" "$compiler" run parts
printf 'say a roof.\n\nresources\n    lib/grammar\n    lib/console\n' > parts/parts.def
check parts-named "without the resource \`book/house\`" "$compiler" run parts
printf 'say a roof.\n\nresources\n    lib/grammar\n    lib/console\n    book/house/attic\n' > parts/parts.def
check parts-none "has no library attic; its libraries are roof, walls" "$compiler" run parts
mkdir parts/house && cp -r $book/house/walls $book/house/roof parts/house
printf 'say a roof.\n\nresources\n    lib/grammar\n    lib/console\n    house\n' > parts/parts.def
"$compiler" add parts lib/joined >/dev/null 2>&1
check parts-own "roof of tile on wall" "$compiler" run parts
# `packages in FOLDER`: an app that has its packages in its own folder, whatever DEF_PHRASE_PKG says
mkdir -p own/app own/other
{ printf 'start app.def\npackages in .packages\n'; from_lib grammar console; } > own/app/package.txt
printf 'say "own".\n\nresources\n    lib/grammar\n    lib/console\n' > own/app/app.def
check own-none "is not installed: run \`def-phrase install $t/own/app\`" "$compiler" run own/app
check own-install "fetching $LIB/console v0.1.0" "$compiler" install own/app
check own-there "$LIB/console	v0.1.0	$t/own/app/.packages/$LIB/console@v0.1.0/console" "$compiler" list own/app
check own-runs "own" env DEF_PHRASE_PKG="$t/nothing" "$compiler" run own/app
check own-here "own" sh -c 'cd own/app && DEF_PHRASE_PKG="$1" "$0" run' "$compiler" "$t/nothing"
check own-check "0 findings" "$compiler" check own/app
check own-add "$LIB/lists v0.1.0" "$compiler" add own/app lib/lists@v0.1.0
check own-added "$t/own/app/.packages/$LIB/lists@v0.1.0/lists" "$compiler" list own/app
check own-only "none" sh -c '[ -e nothing ] || echo none'
cp own/app/app.def own/other/app.def
sed 's|in \.packages|in ../.shared|' own/app/package.txt > own/other/package.txt
check own-beside "packages" "$compiler" install own/other
check own-beside-there "$t/own/other/../.shared" sh -c '[ -d own/.shared/github.com ] && echo "$1/own/other/../.shared"' sh "$t"
check own-beside-runs "own" "$compiler" run own/other
# the same library in another folder is the same hooks: no C compiler is asked for
check own-moved "read" sh -c 'cp -r own/.shared own/.moved && sed "s/shared/moved/" own/other/package.txt > own/moved.txt && mv own/moved.txt own/other/package.txt && CC=no-compiler "$0" problems own/other/app.def && echo read' "$compiler"
for folder in packages /tmp/.packages .packages/more .. ../.. C:/.packages; do
    printf 'start app.def\npackages in %s\n' "$folder" > own/other/package.txt
    check "own-wrong $folder" "line 2: $folder is no folder for packages" "$compiler" run own/other
done
printf 'start app.def\npackages in .a\npackages in .b\n' > own/other/package.txt
check own-twice "line 3: \`packages in\` is said already" "$compiler" run own/other
# in a package that an app uses, the line is nothing
{ printf 'packages in .elsewhere\n'; from_lib grammar joined; echo 'base from example.test/base v1.0.0'; } > git/example.test/shapes.git/package.txt
publish git/example.test/shapes.git v1.9.0
{ printf 'start app.def\npackages in .packages\n'; from_lib grammar console joined; echo 'shapes from example.test/shapes v1.9.0'; } > own/app/package.txt
printf 'say a square.\n\nresources\n    lib/grammar\n    lib/console\n    shapes/flat\n' > own/app/app.def
check own-of-a-package "packages" "$compiler" install own/app
check own-of-a-package-runs "square" "$compiler" run own/app
check own-of-a-package-there "none" sh -c 'find own -name .elsewhere | grep . || echo none'
echo "$total package checks, $failed failed"
[ $failed = 0 ]
