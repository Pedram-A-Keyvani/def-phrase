#!/bin/sh
# Installs def-phrase on a Mac or on Linux:
#
#     curl -fsSL https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/install.sh | sh
#
# It downloads the file for this computer, checks it, puts it in ~/.local/bin, and puts that folder on your PATH, in the
# file your shell reads at its start. It changes nothing else, asks for no password, and says all it does. Run it again
# for a newer version. DEF_PHRASE_BIN is another folder to put it in; DEF_PHRASE_FROM, another address or folder to take it from.
set -eu

say() { printf '%s\n' "$@"; }
stop() { say "def-phrase is not installed: $*" >&2; exit 1; }
has() { command -v "$1" > /dev/null 2>&1; }

get() { # NAME to the file TO
    case $from in
    http*) if has curl; then curl -fsSL "$from/$1" -o "$2"; elif has wget; then wget -qO "$2" "$from/$1"; else stop "it needs curl or wget"; fi ;;
    *) cp "$from/$1" "$2" ;;
    esac || stop "$from/$1 could not be downloaded"
}

on_path() { # puts the folder $bin on PATH, for the shells started from now on
    case ":$PATH:" in *":$bin:"*) return ;; esac
    line="export PATH=\"$bin:\$PATH\""
    case ${SHELL:-} in
    */zsh) file=${ZDOTDIR:-$HOME}/.zshrc ;;
    */bash) if [ "$system" = Darwin ]; then file=$HOME/.bash_profile; else file=$HOME/.bashrc; fi ;;
    */fish) file=${XDG_CONFIG_HOME:-$HOME/.config}/fish/conf.d/def-phrase.fish line="set -gx PATH \"$bin\" \$PATH" ;;
    *) file=$HOME/.profile ;;
    esac
    if ! grep -qsF "$line" "$file"; then
        mkdir -p "$(dirname "$file")"
        printf '\n%s\n' "$line" >> "$file"
        say "Put $bin on your PATH, in $file."
    fi
    again=yes
}

needs() { # what def-phrase works with, and how to get what is not here
    if [ "$system" = Darwin ]; then
        xcode-select -p > /dev/null 2>&1 && return
        say "" "def-phrase also needs Apple's command line tools: git and a C compiler. A window asks now: choose Install."
        xcode-select --install > /dev/null 2>&1 || say "If no window opened, run: xcode-select --install"
        return
    fi
    missing=
    has git || missing="git"
    has gcc || has cc || missing="$missing gcc"
    [ "$missing" ] || return 0
    say "" "def-phrase also needs:$(printf ' %s' $missing). Install it as your system does:"
    if has apt-get; then say "    sudo apt install git gcc libc6-dev"
    elif has dnf; then say "    sudo dnf install git gcc"
    elif has pacman; then say "    sudo pacman -S git gcc"
    elif has zypper; then say "    sudo zypper install git gcc"
    elif has apk; then say "    sudo apk add git gcc musl-dev"
    else say "    git, and gcc with the headers of the C library"; fi
}

install() { # all of it is here before any of it runs, even when the download of this script stops halfway
    from=${DEF_PHRASE_FROM:-https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download}
    bin=${DEF_PHRASE_BIN:-$HOME/.local/bin}
    system=$(uname -s) again=
    [ "$(uname -o 2> /dev/null || true)" = Android ] && stop "on Android it is built in Termux: https://github.com/Pedram-A-Keyvani/def-phrase#build-it-yourself"
    case $system-$(uname -m) in
    Darwin-*) name=mac ;;
    Linux-x86_64) name=linux-x64 ;;
    Linux-aarch64 | Linux-arm64) name=linux-arm64 ;;
    *) stop "there is no file for $system on $(uname -m); build it: https://github.com/Pedram-A-Keyvani/def-phrase#build-it-yourself" ;;
    esac
    file=def-phrase-$name.tar.gz
    here=$(mktemp -d)
    trap 'rm -rf "$here"' EXIT
    say "Downloading $file..."
    get "$file" "$here/$file"
    get SHA256SUMS "$here/SHA256SUMS"
    (
        cd "$here"
        grep " \*\{0,1\}$file\$" SHA256SUMS > sum || exit 1
        if has sha256sum; then sha256sum -c sum; else shasum -a 256 -c sum; fi > /dev/null 2>&1
    ) || stop "$file is not what was released: try again"
    tar xzf "$here/$file" -C "$here"
    mkdir -p "$bin"
    rm -f "$bin/def-phrase" # it may be a link to one you built: only the link goes
    cp "$here/def-phrase" "$bin/def-phrase"
    say "Installed $("$bin/def-phrase" --version) in $bin."
    on_path
    needs
    say ""
    [ "$again" ] && say "Open a new terminal, then:" || say "Now:"
    say "    def-phrase new my-app from github.com/Pedram-A-Keyvani/def-phrase-lib" "    def-phrase run my-app"
}
install
