# What tests of packages begin with, here and in a library: a folder of their own, git repositories made here, and `check`.
# TESTS is this folder, and BOOK the folder of the library that stands in for the one a new app starts with.
compiler=$(cd "$TESTS/.." && pwd)/def-phrase
LIB=$(sed -n 's/^#define STARTER "\(.*\)"/\1/p' "$TESTS/../src/packages/packages.c")
# a folder's own path, not one through a link, as /var is on a Mac; `C:/...` on Windows
path_of() { (cd "$1" && { pwd -W 2>/dev/null || pwd -P; }); }
book=$(path_of "$BOOK")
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
# publish_chapter REPOSITORY CHAPTER VERSION: commits what is there and tags the chapter
publish_chapter() { git -C "$1" add -A && git -C "$1" commit -q --allow-empty -m "$2 $3" && git -C "$1" tag -f "$2/$3" >/dev/null; }

mkdir -p "git/${LIB%/*}"
cp -r "$book" "git/$LIB.git" && rm -rf "git/$LIB.git/.git"
git -C "git/$LIB.git" init -q && git -C "git/$LIB.git" add -A && git -C "git/$LIB.git" commit -qm first
chapters=$(cd "$book" && ls -d */ | tr -d / | grep -vx tests)
for chapter in $chapters; do git -C "git/$LIB.git" tag "$chapter/v0.1.0"; done
from_lib() { printf 'lib from %s\n' "$LIB"; for each; do printf '    %s v0.1.0\n' "$each"; done; }
