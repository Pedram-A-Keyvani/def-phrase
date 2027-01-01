# def-phrase

**Code like a story.** Each sentence says one thing that happens, in plain words, and the next says what
happens then. Sentences that belong together make a paragraph.

```
Sharing a pizza, told as it happens.
====================================

For each guests in [4, 3, 0]:
    Slices is the share of 8 for guests. It did not work?
        Say "I ate alone, because " the reason. Slices is 8.
    Say "Slices for each: " slices.

The whole slices each of PEOPLE gets of SLICES.
-----------------------------------------------
def the share of SLICES for PEOPLE
    No PEOPLE? Give up because "nobody came".
    ⌊SLICES ÷ PEOPLE⌋.

resources
    lib/grammar
    lib/forms
    lib/console
    lib/errors
    lib/lists
    lib/joined
    lib/comparison
    lib/formulas
```

It says `Slices for each: 2` for four people, and for three too: `⌊ ⌋` keeps whole slices, and two are left in the box. Then it says
`I ate alone, because nobody came`, and `Slices for each: 8`.

**A word can prove what it says,** for every value, before the program runs:

```
def the share of SLICES for PEOPLE
        SLICES is at least 0.
        PEOPLE is at least 1.
    ⌊SLICES ÷ PEOPLE⌋.
    Proofs:
    The result is at least 0.
```

Whoever uses it shows first that there is at least one person. An app is made only when all of it is proven:
[how](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md#8-prove-a-word).

This is the compiler. It has no words of its own: they all come from libraries, `def` too. It turns a program
into C, and then into one fast app. **Its code starts in [src/main.c](src/main.c),** which says which file does each step.

## Read in this order

| Page | Read it |
|---|---|
| [Install](#install) and [Start](#start) | first, to run a program |
| [The guide](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md) | to learn the language, step by step |
| [The card](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/CARD.md) | while you write: the language on one page |
| [The samples](https://github.com/Pedram-A-Keyvani/def-phrase-sample#readme) | to see whole programs |
| [The library](https://github.com/Pedram-A-Keyvani/def-phrase-lib#readme) | to see which words there are |

When you need more:

| Page | Is about |
|---|---|
| [MANIFESTO.md](MANIFESTO.md) | what the language is for, and how a word is judged |
| [PACKAGES.md](PACKAGES.md) | using someone's words, and sharing yours |
| [READING.md](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/READING.md) | the exact rules a sentence is read by |
| [Making a library](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/MAKING.md) | adding a word or a new behavior |
| [KERNEL.md](KERNEL.md) | what a library can add to the language: flags, statements, languages, commands |
| [WORKING.md](WORKING.md) | changing the compiler |

An AI agent starts at [AGENTS.md](AGENTS.md).

## Install

On a Mac or Linux, in a terminal:

```console
curl -fsSL https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/install.sh | sh
```

On Windows, in PowerShell:

```console
irm https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest/download/install.ps1 | iex
```

Then open a new terminal. Run the same line again for a newer version.

For VS Code, install [the extension](https://github.com/Pedram-A-Keyvani/def-phrase-editor#install) too.

### What it installs

It downloads def-phrase, checks the file, puts it in a folder of your own, and adds that folder to your PATH
([install.sh](install/install.sh), [install.ps1](install/install.ps1)). To remove def-phrase, delete it from there.

def-phrase also needs a C compiler (gcc 8, clang 6, or newer) and `git`:

| | def-phrase is in | C compiler | `git` |
|---|---|---|---|
| Mac | `~/.local/bin` | Apple's command line tools: a window offers them | comes with those tools |
| Linux | `~/.local/bin` | it says how to install gcc | it says how to install it |
| Windows | `%LOCALAPPDATA%\Programs\def-phrase` | included | it installs Git for Windows |

A gcc older than 10 needs `make` too. The files are also at
[the latest release](https://github.com/Pedram-A-Keyvani/def-phrase/releases/latest).

### Build it yourself

You need `git`, `make` and a C compiler:

```console
git clone https://github.com/Pedram-A-Keyvani/def-phrase.git
make -C def-phrase install
```

`~/.local/bin/def-phrase` is then a link into that folder, so keep the folder. `make -C def-phrase uninstall` removes the link.

- **Android:** use Termux, after `pkg install git make clang`. Keep your folders in its home, `~`.
- **Windows:** use the UCRT64 window of MSYS2, after `pacman -S --needed git make mingw-w64-ucrt-x86_64-gcc`. Put
  `C:\msys64\ucrt64\bin` and `C:\msys64\home\YOU\def-phrase` on your PATH, where YOU is your name in Windows.

## Start

```console
def-phrase new my-app from github.com/Pedram-A-Keyvani/def-phrase-lib
def-phrase run my-app
```

The address is that of the library the app is written with. The first line makes a folder with a small program, `my-app.def`, and
`package.txt`, which lists what the app uses. The first
run takes some seconds more, once. Now read [the guide](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/GUIDE.md).

## Commands

`PROGRAM` is a `.def` file, or an app's folder. Leave it out to use the app in the current folder.

| Command | Does |
|---|---|
| `def-phrase new FOLDER from ADDRESS` | makes a new app, written with the library at ADDRESS |
| `def-phrase run PROGRAM` | compiles and runs it |
| `def-phrase proofs PROGRAM` | shows what each word proves, and what is not proven |
| `def-phrase build PROGRAM OUTPUT` | makes the app OUTPUT, when all of it is proven |
| `def-phrase problems [--json] PROGRAM` | says the error that stops it |
| `def-phrase --version` | says which version this is |

To write with the language `def`:

| Command | Does |
|---|---|
| `def-phrase find "WORDS" [PROGRAM]` | writes a sentence for WORDS, and lists the closest phrases |
| `def-phrase plan "PLAN" [PROGRAM]` | drafts a program from steps in plain words |
| `def-phrase describe LINE [PROGRAM]` | drafts the comment for the word at LINE |
| `def-phrase read PROGRAM` | shows how each sentence is grouped |
| `def-phrase check PROGRAM` | says what could be cleaner in the program's words |
| `def-phrase words PROGRAM` | lists every phrase the program can use, and where it is |
| `def-phrase index [PROGRAM]` | makes a page of every phrase of every library; with `--models`, how to write them first, for an AI |

`find`, `plan` and `describe` take `--json` too. `def-phrase help PROGRAM` lists the commands of the program's language.

For packages (see [PACKAGES.md](PACKAGES.md)):

| Command | Does |
|---|---|
| `def-phrase add PROGRAM PACKAGE[@VERSION]` | adds a package, or moves it to its newest version |
| `def-phrase remove PROGRAM PACKAGE` | removes one |
| `def-phrase install PROGRAM` | downloads the packages the app lists |
| `def-phrase list PROGRAM` | lists them, with their versions |

To look inside the compiler, `def-phrase c PROGRAM` shows the C it writes, `def-phrase kinds PROGRAM` the kinds of
value it worked out.

## Not there yet

- **Windows is new.** `in parallel` goes through the items one after another there, in the program itself, so what
  it changes stays changed. Keep file names to English letters.
- Kinds are not followed into lists and tables.
- Packages have no `update` or `tidy` command.
- `in upper case` and `in lower case` change English letters only.

## License

[MIT](LICENSE). An app you build has parts of def-phrase in it, and of the packages it uses: the license asks that their notice goes with the app.
The Windows download also has a C compiler, gcc, with licenses of its own, in `ucrt64/share/licenses`.
