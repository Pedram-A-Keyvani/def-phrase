# def-phrase

**Code like a story.** A program in def-phrase is told, not coded: each line says one thing that
happens, in plain words, and the next line says what happens then. What we believe, and how we decide, is in
the [manifesto](MANIFESTO.md).

```
Sharing a pizza, told as it happens.
====================================

The slices each of PEOPLE gets of SLICES.
-----------------------------------------
def share of SLICES for PEOPLE
    give up because "nobody came" when PEOPLE = 0
    SLICES / PEOPLE

for each guests in [4, 0]
    slices is share of 8 for guests
    it did not work?
        say "I ate alone, because " the reason
        slices is 8
    say "Slices for each: " slices

resources
    lib/languages/def
    lib/forms
    lib/console
    lib/errors
    lib/lists
    lib/joined
    lib/comparison
    lib/math
```

It says `Slices for each: 2`, then `I ate alone, because nobody came`, then `Slices for each: 8`.

def-phrase is a small kernel, written in C, that compiles programs into one native app. It is an
umbrella for languages: it has no words of its own. The words, and even the language `def`
that programs are written in, come from libraries. The examples use one called `lib`. `def` tells
what a new phrase means. A comment is plain lines with `---` under them, or `===` under what the
file is.

## Install

def-phrase is one file. It needs a C compiler (gcc 8 or clang 6, or newer; a gcc older than 10 needs `make` too), because it
turns programs into C, and `git`, which fetches packages. The first program it runs takes some seconds more: it gets ready for your computer, once.

### On a Mac

One file for every Mac, with an Apple or an Intel chip. The first line installs Apple's command line tools, with `git` and
the C compiler: a window asks; choose **Install**, and wait until it is done. The last puts `~/.local/bin` on your PATH.

```console
xcode-select --install
mkdir -p ~/.local/bin
curl -fsSL https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/def-phrase-mac.tar.gz | tar xz -C ~/.local/bin
echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.zshrc
```

Open a new Terminal window: `def-phrase --version` says the version.

### On Linux

Install `git` and `gcc` as your system does (`sudo apt install git gcc libc6-dev`, `sudo dnf install git gcc`,
`sudo apk add git gcc musl-dev`). On an ARM computer, write `linux-arm64` for `linux-x64`.

```console
mkdir -p ~/.local/bin
curl -fsSL https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/def-phrase-linux-x64.tar.gz | tar xz -C ~/.local/bin
```

If the command `def-phrase` is then not found, `~/.local/bin` is not on your PATH yet: log out and in again, or add it.

### On Windows

1. Install [Git for Windows](https://git-scm.com/download/win) and [MSYS2](https://www.msys2.org), which has the C compiler.
   Open MSYS2's **UCRT64** window from the Start menu, and get it:

   ```console
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc
   ```

2. Download [def-phrase-windows-x64.zip](https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/def-phrase-windows-x64.zip), and unpack it in a folder of its own, like `C:\def-phrase`.
3. Put both on your PATH. In the Start menu, find **Edit environment variables for your account**, choose **Path**,
   **Edit**, and add these two with **New**:

   ```
   C:\msys64\ucrt64\bin
   C:\def-phrase
   ```

4. Open a new PowerShell window: `def-phrase --version` says the version.

### Newer versions, and VS Code

A newer version goes over the old one the same way. For VS Code, install
[the extension](https://github.com/Pedram-A-Keyvani/def-phrase-editor#install), then quit and open VS Code again.

### Build it yourself

With `git`, `make` and a C compiler, on any of these or in Termux on Android (`pkg install git make clang`; keep your folders in
Termux's home, `~`, as Android runs no program from shared storage):

```console
git clone https://github.com/Pedram-A-Keyvani/def-phrase.git
make -C def-phrase install
```

This makes `~/.local/bin/def-phrase` a link to the one in the folder, so keep the folder. `make -C def-phrase uninstall`
removes it. On Windows, run them in the UCRT64 window, after `pacman -S --needed git make mingw-w64-ucrt-x86_64-gcc`, and put
the folder on your PATH in place of `C:\def-phrase`: `C:\msys64\home\YOU\def-phrase`, where YOU is your name in Windows.

## Start

```console
def-phrase new my-app       # makes my-app/ with package.txt, package.sum and my-app.def
def-phrase run my-app
```

## How a program becomes an app

```
your lines
    │  1. the language's reader (from a library) reads them into a tree of calls
    ▼
a tree
    │  2. the kernel works out what kind of value is where, makes a copy of each word for
    ▼     each kind, and writes plain C
C, then an app
```

Step 2 is what makes the app fast, and it is the same for every language.

## Guidelines

1. **A file sees what it uses.** A file reads its own words and the words of its `resources`, the files it
   names at its end, not what those files use in turn. That goes for languages too: a program written in
   def-phrase names `lib/languages/def`, even when its other libraries use it already. Name the one
   language file you write with: `lib/languages/def`, `lib/languages/machine`, not the whole folder.
   Two files may use each other, and each sees all the other's words; but neither can take a
   name the other shares (`NAME from FILE`), and a file does not use itself.
2. **Every word comes from a library.** `def`, `say`, `is` and `+` are all library words.
3. **The kernel knows six words:** `resources`, and the five entries that libraries are written with:
   `language`, `modifier`, `statement`, `flag` and `mistake` ([KERNEL.md](KERNEL.md)).
4. **C is the one body the kernel reads itself**, because C is what it writes. Any other body is
   read by a language.
5. **Hooks run only while compiling.** The app contains only what the program asks for.
6. **Speed comes first.** A change that makes any app slower is not merged. Compile time does not
   count.

## Commands

`PROGRAM` is a `.def` file, or a folder with a `package.txt`. Leave it out to use the app in the
current folder.

| Command | Does |
|---|---|
| `def-phrase run PROGRAM` | compiles and runs it |
| `def-phrase build PROGRAM OUTPUT` | makes the app OUTPUT |
| `def-phrase c PROGRAM` | shows the C it writes |
| `def-phrase kinds PROGRAM` | shows the kinds of value it worked out |
| `def-phrase words PROGRAM` | lists every phrase the program can use, and where it is |
| `def-phrase problems [--json] PROGRAM` | the error that stops it, as one line for an editor, or as JSON with its column and the lines written another way that fix it |
| `def-phrase new FOLDER` | makes a new app |
| `def-phrase add PROGRAM PACKAGE[@VERSION]` | adds a package |
| `def-phrase remove PROGRAM PACKAGE` | removes a package |
| `def-phrase install PROGRAM` | fetches the packages the app needs |
| `def-phrase list PROGRAM` | lists the packages and their versions |
| `def-phrase --version` | says which kernel this is |

Any other command belongs to the program's language, and `def-phrase help [PROGRAM]` lists them.
def-phrase has these; start a program with `plan`:

| Command | Does |
|---|---|
| `def-phrase plan [--json] "PLAN" [PROGRAM]` | drafts a program from a plan in plain words, a step to a sentence or a line, and leaves a step no phrase says as a comment with the closest phrases and a new word that would say it; a plan under a def's line is its body |
| `def-phrase find [--json] "WORDS" [PROGRAM]` | writes the lines for what WORDS ask, and lists phrases that say or do something like it |
| `def-phrase describe [--json] LINE [PROGRAM]` | drafts the comment over the def at LINE: a line for each of its lines, a sign said in words, and what it gives; or the values it gives, with an example |
| `def-phrase index [PROGRAM]` | a page with every phrase of every library; `--write` writes the libraries' standard find indexes ([the format](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/languages/def/INDEX.md)) |
| `def-phrase read PROGRAM` | shows how each line is grouped |
| `def-phrase check PROGRAM` | says what could be cleaner in the program's own words |

## Packages

A package is a folder with a `package.txt`, in a git repository. A version is a git tag, like
`v1.2.0`. `my-app/package.txt`:

```
start my-app.def
needs github.com/Pedram-A-Keyvani/def-phrase-lib v0.51.0 as lib
```

- `start FILE` is the file the app begins in. A package without it is a library.
- `index FILE` names a library's standard find index (the default is `find.index`). The language
  `def` reads it to rank suggestions in `find`, `plan` and the editor; `def-phrase index --write`
  writes it. See `def-phrase-lib/languages/def/INDEX.md`.
- `needs ADDRESS VERSION as NAME` lets the app name `NAME/FILE` under `resources`, like `lib/math`.
- `replace ADDRESS => FOLDER` uses a folder instead, to work on a package.
- `package.sum` records the exact versions used. Keep it with the app.
- Packages are kept in `~/.def-phrase/pkg`. `run` and `build` never download anything.
- **A package can run C on your machine while your app compiles.** Add only what you trust.

## Where to read more

| Page | About |
|---|---|
| [MANIFESTO.md](MANIFESTO.md) | what the language is for, and how a word or a line is judged |
| [KERNEL.md](KERNEL.md) | the kernel's words, and how to add words or a whole language |

## Working on the kernel

| Folder | Holds |
|---|---|
| `src/` | the kernel: lines, `resources`, entries and hooks, the tree, kinds, C |
| `runtime/` | what every app carries: values, memory, errors |
| `tests/` | programs with the output they must give |

- `make check` runs every test program, the package checks, and every `Example:` in the comments
  of def-phrase-lib. It also fails if an app leaves memory unfreed.
- The workflow **Mac**, under Actions, runs the same on a Mac: start it by hand, for any branch.
- Run it with clang too: `make clean`, then `CC=clang make check`.
- To run under the memory checkers:
  `DEF_PHRASE_CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all" make check`.

## Not there yet

- Windows is new: its tests are run by hand (Actions > Windows). There, `in parallel` goes through the items one
  after another, in the program itself, so what else its lines change stays changed. The names of files
  given to `def-phrase` are best kept to English letters.
- Kinds are not followed into lists and tables.
- Packages have no `update` or `tidy` command.
- Capital letters: `in upper case` and `in lower case` change English letters only.
