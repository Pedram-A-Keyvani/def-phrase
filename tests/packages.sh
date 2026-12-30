#!/bin/sh
# Packages and chapters: new, add, remove, install and list.
. "$(dirname "$0")/setup.sh"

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
