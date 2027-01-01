#!/bin/sh
# Packages and chapters: new, add, remove, install and list.
# The library is tests/tiny, at an address of its own.
TESTS=$(cd "$(dirname "$0")" && pwd) BOOK=$TESTS/tiny
. "$TESTS/setup.sh"

# two packages without chapters, one that needs the other
repo example.test/base
from_lib language > git/example.test/base.git/package.txt
printf 'word a side\n    "side"\n\nresources\n    lib/language\n' > git/example.test/base.git/side.def
publish git/example.test/base.git v1.0.0
repo example.test/shapes
{ from_lib language words; echo 'base from example.test/base v1.0.0'; } > git/example.test/shapes.git/package.txt
printf 'word a square\n    "square " then a side\n\nresources\n    lib/language\n    lib/words\n    base/side\n' > git/example.test/shapes.git/flat.def
publish git/example.test/shapes.git v1.0.0

check new "$LIB" "$compiler" new app from "$LIB"
check new-whose "say which library it is written with: \`def-phrase new other from ADDRESS\`" "$compiler" new other
check new-no-address "../words is not the address of a library" "$compiler" new other from ../words
check new-usage "new FOLDER from ADDRESS" "$compiler" new other from
check new-no-starter "example.test/shapes has no chapter starter with a version" "$compiler" new other from example.test/shapes
check new-nothing-made "no folder" sh -c '[ -e other ] || echo no folder'
check new-there "package.txt is there already" "$compiler" new app from "$LIB"
check new-files "Hello world!" "$compiler" run app
check new-sum "$LIB words/v0.1.0" cat app/package.sum
check new-start "start app.def

lib from $LIB
    language  v0.1.0
    words     v0.1.0" cat app/package.txt
check run-here "Hello world!" sh -c 'cd app && "$0" run' "$compiler"
check list-here "$LIB/words	v0.1.0" sh -c 'cd app && "$0" list' "$compiler"
check no-start "has no \`start FILE\` line" sh -c 'mkdir -p nostart && printf "// nothing\n" > nostart/package.txt && "$0" run nostart' "$compiler"
printf 'say a square\n\nresources\n    lib/language\n    lib/words\n    shapes/flat\n' > app/app.def
check not-listed "is its package in package.txt" "$compiler" run app
check add "example.test/shapes v1.0.0" "$compiler" add app example.test/shapes
check runs "square side" "$compiler" run app
check list "example.test/base	v1.0.0" "$compiler" list app
check sum "example.test/base v1.0.0" cat app/package.sum

# a newer version of a package, asked for by the app: the highest wins
printf 'word a side\n    "edge"\n\nresources\n    lib/language\n' > git/example.test/base.git/side.def
publish git/example.test/base.git v1.2.0
check newest "example.test/base v1.2.0" "$compiler" add app example.test/base
check newest-runs "square edge" "$compiler" run app
check shapes-same "example.test/shapes	v1.0.0" "$compiler" list app

# five at once, with nothing kept: each gets what it asked for, whoever keeps it first
rm -rf cache
check together "0 failed" sh -c 'failed=0 all=; for n in 1 2 3 4 5; do cp -r app same$n; "$0" install same$n >/dev/null 2>&1 & all="$all $!"; done
    for one in $all; do wait $one || failed=$((failed + 1)); done; echo "$failed failed"' "$compiler"
# one as an older def-phrase kept it, without its hash, is taken again
rm -f cache/example.test/base@*/.hash
check kept-before "fetching example.test/base" "$compiler" install app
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
shelf=git/example.test/book.git
repo example.test/book
mkdir $shelf/cards $shelf/deck $shelf/other
from_lib language words > $shelf/package.txt
printf 'word a card\n    "card one"\n\nresources\n    lib/language\n' > $shelf/cards/cards.def
printf 'word a deck\n    "deck of " then a card\n\nresources\n    lib/language\n    lib/words\n    cards\n' > $shelf/deck/deck.def
printf 'word another\n    "other"\n\nstatement remark WORDS\n    hook line\n        return;\n\nresources\n    lib/language\n' > $shelf/other/other.def
publish_chapter $shelf cards v0.1.0
publish_chapter $shelf deck v0.1.0
publish_chapter $shelf other v0.3.0
"$compiler" new reader from "$LIB" >/dev/null 2>&1
printf 'say a deck\n\nresources\n    lib/language\n    lib/words\n    book/deck\n' > reader/reader.def
check book-whole "has chapters, each with versions of its own: say which one, as example.test/book/CHAPTER. They are cards, deck, other" "$compiler" add reader example.test/book
check chapter-none "has no chapter dek with a version; its chapters are cards, deck, other" "$compiler" add reader example.test/book/dek
check chapter-add "example.test/book/deck v0.1.0" "$compiler" add reader example.test/book/deck
check chapter-listed "book from example.test/book
    deck  v0.1.0" cat reader/package.txt
check chapter-brings "example.test/book/cards	v0.1.0" "$compiler" list reader
check chapter-runs "deck of card one" "$compiler" run reader
# what a chapter uses is its own business: the app does not see it, and lists what it uses itself
printf 'say a card\n\nresources\n    lib/language\n    lib/words\n    book/cards\n' > reader/reader.def
check chapter-not-listed "book/cards is not listed in package.txt: \`def-phrase add $t/reader book/cards\` adds its latest version" "$compiler" run reader
printf 'say another\n\nresources\n    lib/language\n    lib/words\n    book/none\n' > reader/reader.def
check chapter-unknown "example.test/book has no chapter none; its chapters are" "$compiler" run reader
printf 'remark this\n\nresources\n    lib/language\n    lib/words\n    book/deck\n' > reader/reader.def
check chapter-statement "this line needs the resource \`book/other\`" "$compiler" run reader
# a new version of one chapter leaves the others as they are
printf 'word a card\n    "card two"\n\nresources\n    lib/language\n' > $shelf/cards/cards.def
publish_chapter $shelf cards v0.2.0
printf 'say a deck\n\nresources\n    lib/language\n    lib/words\n    book/deck\n' > reader/reader.def
check chapter-same "deck of card one" sh -c '"$0" install reader >/dev/null && "$0" run reader' "$compiler"
check chapter-newer "deck of card two" sh -c '"$0" add reader book/cards >/dev/null && "$0" run reader' "$compiler"
check chapter-column "    deck   v0.1.0
    cards  v0.2.0" cat reader/package.txt
check chapter-old "book/cards v0.1.0" "$compiler" add reader book/cards@v0.1.0
publish_chapter $shelf deck v0.2.0
check chapter-raised "book/cards is now v0.2.0: example.test/book/deck v0.2.0 needs it" "$compiler" add reader book/deck
check chapter-remove "removed book/deck" "$compiler" remove reader book/deck
"$compiler" remove reader book/cards >/dev/null 2>&1
check book-gone "none" sh -c 'grep -q book reader/package.txt || echo none'
# a chapter that uses one with no version yet
mkdir $shelf/early $shelf/late
printf 'word early\n    1\n\nresources\n    lib/language\n' > $shelf/early/early.def
printf 'word late\n    early\n\nresources\n    lib/language\n    early\n' > $shelf/late/late.def
publish_chapter $shelf late v0.1.0
check chapter-untagged "uses early, which had no version by then: tag it first, as early/v0.1.0" "$compiler" add reader example.test/book/late

# another app of the same repository: its chapters are used as they are, with the versions of what they use
mkdir -p beside/parts
{ echo 'start beside.def'; from_lib language words; } > beside/package.txt
printf 'word a gizmo\n    "gizmo " then 1\n\nresources\n    lib/language\n    lib/words\n' > beside/parts/parts.def
printf 'say a gizmo\n\nresources\n    lib/language\n    lib/words\n    near/parts\n' > reader/reader.def
printf 'near from ../beside\n' >> reader/package.txt
check beside-runs "gizmo 1" sh -c '"$0" install reader >/dev/null && "$0" run reader' "$compiler"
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
printf 'language plain\n    hook define WORD\n        WORD["reads"] is "nothing".\n' > git/example.test/nolib.git/plain.def
total=$((total + 1))
"$compiler" problems "git/example.test/nolib.git/plain.def" >/dev/null 2>&1 || { failed=$((failed + 1)); echo "FAILED problems of a file in a package with no package.txt"; }
check "an app still needs its package.txt" "def-phrase new" "$compiler" run "git/example.test/nolib.git/plain.def"
# a chapter with a folder for each part, however deep: its name brings all of them, and a part finds another by its name
mkdir -p $shelf/house/walls $shelf/house/roof/tiles $shelf/house/yard
printf 'word a wall\n    "wall"\n\nresources\n    lib/language\n' > $shelf/house/walls/walls.def
printf 'word a tile\n    "tile on " then a wall\n\nresources\n    lib/language\n    lib/words\n    walls\n' > $shelf/house/roof/tiles/tiles.def
printf 'word a roof\n    "roof of " then a tile\n\nresources\n    lib/language\n    lib/words\n    tiles\n' > $shelf/house/roof/roof.def
printf 'word a wall\n    "another"\n\nresources\n    lib/language\n' > $shelf/house/yard/fence.def # no part: it has no yard.def
publish_chapter $shelf house v0.1.0
"$compiler" new parts from "$LIB" >/dev/null 2>&1
printf 'say a roof\nsay a wall\n\nresources\n    lib/language\n    lib/words\n    book/house\n' > parts/parts.def
check parts-add "example.test/book/house v0.1.0" "$compiler" add parts example.test/book/house
check parts-run "roof of tile on wall
wall" "$compiler" run parts
printf 'say a roof\n\nresources\n    lib/language\n    lib/words\n    book/house/roof\n' > parts/parts.def
check parts-one "roof of tile on wall" "$compiler" run parts
printf 'say a roof\n\nresources\n    lib/language\n    lib/words\n' > parts/parts.def
check parts-named "this line needs the resource \`book/house\`" "$compiler" run parts
printf 'say a roof\n\nresources\n    lib/language\n    lib/words\n    book/house/attic\n' > parts/parts.def
check parts-none "has no library attic; its libraries are roof, walls" "$compiler" run parts
mkdir parts/house && cp -r $shelf/house/walls $shelf/house/roof parts/house
printf 'say a roof\n\nresources\n    lib/language\n    lib/words\n    house\n' > parts/parts.def
"$compiler" add parts lib/numbers >/dev/null 2>&1
check parts-own "roof of tile on wall" "$compiler" run parts
# `packages in FOLDER`: an app that has its packages in its own folder, whatever DEF_PHRASE_PKG says
mkdir -p own/app own/other
{ printf 'start app.def\npackages in .packages\n'; from_lib language words; } > own/app/package.txt
printf 'say "own"\n\nresources\n    lib/language\n    lib/words\n' > own/app/app.def
check own-none "is not installed: run \`def-phrase install $t/own/app\`" "$compiler" run own/app
check own-install "fetching $LIB/words v0.1.0" "$compiler" install own/app
check own-there "$LIB/words	v0.1.0	$t/own/app/.packages/$LIB/words@v0.1.0/words" "$compiler" list own/app
check own-runs "own" env DEF_PHRASE_PKG="$t/nothing" "$compiler" run own/app
check own-here "own" sh -c 'cd own/app && DEF_PHRASE_PKG="$1" "$0" run' "$compiler" "$t/nothing"
check own-add "$LIB/numbers v0.1.0" "$compiler" add own/app lib/numbers@v0.1.0
check own-added "$t/own/app/.packages/$LIB/numbers@v0.1.0/numbers" "$compiler" list own/app
check own-only "none" sh -c '[ -e nothing ] || echo none'
cp own/app/app.def own/other/app.def
sed 's|in \.packages|in ../.shared|' own/app/package.txt > own/other/package.txt
check own-beside "packages" "$compiler" install own/other
check own-beside-there "$t/own/other/../.shared" sh -c '[ -d own/.shared/example.test ] && echo "$1/own/other/../.shared"' sh "$t"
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
{ printf 'packages in .elsewhere\n'; from_lib language words; echo 'base from example.test/base v1.0.0'; } > git/example.test/shapes.git/package.txt
publish git/example.test/shapes.git v1.9.0
{ printf 'start app.def\npackages in .packages\n'; from_lib language words; echo 'shapes from example.test/shapes v1.9.0'; } > own/app/package.txt
printf 'say a square\n\nresources\n    lib/language\n    lib/words\n    shapes/flat\n' > own/app/app.def
check own-of-a-package "packages" "$compiler" install own/app
check own-of-a-package-runs "square" "$compiler" run own/app
check own-of-a-package-there "none" sh -c 'find own -name .elsewhere | grep . || echo none'
echo "$total package checks, $failed failed"
[ $failed = 0 ]
