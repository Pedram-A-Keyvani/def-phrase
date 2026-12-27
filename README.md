# def-phrase

**Code like a story.** A program in def-phrase is told, not coded: each line says one thing that
happens, in plain words, and the next line says what happens then. What we believe, and how we decide, is in
the [manifesto](MANIFESTO.md).

```
Sharing a pizza, told as it happens.
====================================

The slices each of PEOPLE gets of SLICES.
-----------------------------------------
def the share of SLICES for PEOPLE
    give up because "nobody came" when PEOPLE = 0
    SLICES ÷ PEOPLE

for each guests in [4, 0]
    slices is the share of 8 for guests
    it did not work?
        say "I ate alone, because " the reason
        slices is 8
    say "Slices for each: " slices

resources
    lib/language
    lib/forms
    lib/console
    lib/errors
    lib/lists
    lib/joined
    lib/comparison
    lib/formulas
```

It says `Slices for each: 2`, then `I ate alone, because nobody came`, then `Slices for each: 8`.

def-phrase is a small kernel, written in C, that compiles programs into one native app. It is an
umbrella for languages: it has no words of its own. The words, and even the language `def`
that programs are written in, come from libraries. The examples use one called `lib`. `def` tells
what a new phrase means. A comment is plain lines with `---` under them, or `===` under what the
file is.

## Install

On a Mac or Linux, in a terminal:

```console
curl -fsSL https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/install.sh | sh
```

On Windows, in PowerShell:

```console
irm https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/install.ps1 | iex
```

Then open a new terminal, and [start](#start). The same line brings a newer version. The first program takes some seconds
more: def-phrase gets ready for your computer, once.

What the line does, and it says so as it goes: it downloads def-phrase, checks that it is what was released, puts it in a
folder of your own, and puts that folder on your PATH ([install.sh](install/install.sh), [install.ps1](install/install.ps1)).
def-phrase works with two more programs, a C compiler, because it turns programs into C, and `git`, which fetches packages:

| | It is put in | The C compiler | `git` |
|---|---|---|---|
| Mac | `~/.local/bin` | Apple's command line tools: a window asks to install them, when they are not there | the same |
| Linux | `~/.local/bin` | it says how to install gcc, when there is none | it says how |
| Windows | `%LOCALAPPDATA%\Programs\def-phrase` | comes with it | it installs Git for Windows, with `winget`, when there is none |

The C compiler is gcc 8 or clang 6, or newer; a gcc older than 10 needs `make` too.

For VS Code, install [the extension](https://github.com/Pedram-A-Keyvani/def-phrase-editor#install), then quit and open VS Code again.
To remove def-phrase, delete it from its folder. The files are also at
[the latest release](https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest), to download by hand.

### Build it yourself

With `git`, `make` and a C compiler, on any of these or in Termux on Android (`pkg install git make clang`; keep your folders in
Termux's home, `~`, as Android runs no program from shared storage):

```console
git clone https://github.com/Pedram-A-Keyvani/def-phrase.git
make -C def-phrase install
```

This makes `~/.local/bin/def-phrase` a link to the one in the folder, so keep the folder. `make -C def-phrase uninstall`
removes it. On Windows, run them in the UCRT64 window, after `pacman -S --needed git make mingw-w64-ucrt-x86_64-gcc`, and put
`C:\msys64\ucrt64\bin` and `C:\msys64\home\YOU\def-phrase` on your PATH, where YOU is your name in Windows.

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
   def-phrase names `lib/language`, even when its other libraries use it already.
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
| `def-phrase index [PROGRAM]` | a page with every phrase of every library; `--write` writes the libraries' standard find indexes ([the format](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/language/def/INDEX.md)) |
| `def-phrase read PROGRAM` | shows how each line is grouped |
| `def-phrase check PROGRAM` | says what could be cleaner in the program's own words |

## The shape of an app

An app is told like a book: the story, and its chapters.

```
black-jack/
    package.txt               what the app takes from outside
    black-jack.def            the story: what happens, from the first line to the last
    cards/
        cards.def             a chapter: the words about cards
    game/
        game.def              a chapter: the words of the game
```

- **A chapter is a folder with all it needs.** Its files say what they use under `resources`, so it can be read, checked and
  used alone, and chapters can be read in any order. The resource `cards` brings in the whole chapter, from the story or from another.
- **The one `package.txt` is for the whole app.** Its own chapters are not listed in it, and have none.
- `def-phrase check` says when a file lies beside the story in place of in a chapter.

## Packages

What an app takes from outside comes from git repositories. One with chapters is a book, and each
chapter has versions of its own. `my-app/package.txt`:

```
start my-app.def

lib from github.com/Pedram-A-Keyvani/def-phrase-lib
    language  v0.1.0
    console   v0.1.0
```

- `start FILE` is the file the app begins in. A package without it is a library.
- `NAME from ADDRESS` is a book, and each line under it a chapter the app takes, with its version: the resource
  `lib/console`. A new version of one chapter leaves the others as they are.
- `def-phrase add my-app lib/random` adds a chapter, or moves it to its newest version: it writes that one line.
  `def-phrase add my-app github.com/someone/black-jack/cards` takes a chapter of anyone's app.
- `NAME from ADDRESS VERSION` is a package without chapters: `NAME` brings in all its files, `NAME/FILE` one.
- `NAME from ../FOLDER` is another app of the same repository, whose chapters are used as they are.
- `replace ADDRESS => FOLDER` uses a folder instead, to work on a book.
- What a chapter uses itself comes with it, and is not listed: the chapters beside it as they were tagged by then, and other
  books by its own `package.txt`. When two ask for one chapter, the higher version is used, and a line of yours that has to
  move is moved, and said.
- `package.sum` records everything the app is built with, and a hash of it. Keep it with the app.
- Packages are kept in `~/.def-phrase/pkg`. `run` and `build` never download anything.
- **A package can run C on your machine while your app compiles.** Add only what you trust.

### Making a chapter others can use

Any chapter of an app or a library in a git repository can be used from outside. Give it a version with a tag that has its name:

```console
git tag cards/v0.1.0
git push origin cards/v0.1.0
```

A chapter it uses needs a version too, and `def-phrase add` says when one has none. A library also has a find index in each
chapter, which `def-phrase index --write PROGRAM` writes ([the format](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/language/def/INDEX.md)).

## Where to read more

| Page | About |
|---|---|
| [MANIFESTO.md](MANIFESTO.md) | what the language is for, and how a word or a line is judged |
| [GUIDE.md](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md) | how an app is written, step by step |
| [CARD.md](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/CARD.md) | the language on one page |
| [def-phrase-lib](https://github.com/Pedram-A-Keyvani/def-phrase-lib#readme) | the chapters of words, and what each gives |
| [READING.md](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/READING.md) | how a line is read and grouped, in full |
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

## License

[MIT](LICENSE). An app you build has parts of def-phrase in it, and of the packages it uses: the license asks that their notice goes with the app.
The Windows download also has a C compiler, gcc, with licenses of its own, in `ucrt64/share/licenses`.
