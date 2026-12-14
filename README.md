# deflang

deflang-c is a small kernel, written in C, that compiles programs into one native app. It is an
umbrella for languages: it has no words of its own. The words, and even the language def-lang,
come from libraries. [deflang-lib](https://github.com/Pedram-A-Keyvani/deflang-lib) is the
standard one.

```
use lib/languages/def
use lib/console
use lib/math

def double NUMBER
    NUMBER * 2

say double 21          // 42
```

## Install

You need Linux (or Termux on Android), `git`, `make` and a C compiler (`gcc`, `clang` or `cc`).

```console
git clone https://github.com/Pedram-A-Keyvani/deflang-c.git
make -C deflang-c install
```

This puts `deflang` in `~/.local/bin`. `make -C deflang-c uninstall` removes it.

In Termux, run `pkg install git make clang` first, and keep your folders in Termux's home (`~`),
not in shared storage: Android runs no program from there.

## Start

```console
deflang new my-app       # makes my-app/ with package.txt, package.sum and my-app.def
deflang run my-app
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

1. **A file sees what it uses.** A file reads its own words and the words of the files it `use`s,
   not what those files use in turn. That goes for languages too: a program written in def-lang
   says `use lib/languages/def`, even when its other libraries use it already. Name the one
   language file you write with: `lib/languages/def`, `lib/languages/machine`, not the whole folder.
2. **Every word comes from a library.** `def`, `say`, `is` and `+` are all library words.
3. **The kernel knows six words:** `use`, and the five entries that libraries are written with:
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
| `deflang run PROGRAM` | compiles and runs it |
| `deflang build PROGRAM OUTPUT` | makes the app OUTPUT |
| `deflang c PROGRAM` | shows the C it writes |
| `deflang kinds PROGRAM` | shows the kinds of value it worked out |
| `deflang words PROGRAM` | lists every phrase the program can use, and where it is |
| `deflang problems PROGRAM` | the error that stops it, as one line, for an editor |
| `deflang new FOLDER` | makes a new app |
| `deflang add PROGRAM PACKAGE[@VERSION]` | adds a package |
| `deflang remove PROGRAM PACKAGE` | removes a package |
| `deflang install PROGRAM` | fetches the packages the app needs |
| `deflang list PROGRAM` | lists the packages and their versions |
| `deflang --version` | says which kernel this is |

Any other command belongs to the program's language. def-lang has these:

| Command | Does |
|---|---|
| `deflang find "WORDS" [PROGRAM]` | writes the lines for what WORDS ask, and lists phrases like them |
| `deflang index [PROGRAM]` | a page with every phrase of every library |
| `deflang read PROGRAM` | shows how each line is grouped |
| `deflang check PROGRAM` | says what could be cleaner in the program's own words |

## Packages

A package is a folder with a `package.txt`, in a git repository. A version is a git tag, like
`v1.2.0`.

```
// my-app/package.txt
start my-app.def
needs github.com/Pedram-A-Keyvani/deflang-lib v0.9.0 as lib
```

- `start FILE` is the file the app begins in. A package without it is a library.
- `needs ADDRESS VERSION as NAME` lets the app write `use NAME/FILE`, like `use lib/math`.
- `replace ADDRESS => FOLDER` uses a folder instead, to work on a package.
- `package.sum` records the exact versions used. Keep it with the app.
- Packages are kept in `~/.deflang/pkg`. `run` and `build` never download anything.
- **A package can run C on your machine while your app compiles.** Add only what you trust.

## Where to read more

| Page | About |
|---|---|
| [KERNEL.md](KERNEL.md) | the kernel's words, and how to add words or a whole language |
| [deflang-lib DEFLANG.md](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/DEFLANG.md) | how def-lang lines are read, grouped and checked |
| [deflang-sample GUIDE.md](https://github.com/Pedram-A-Keyvani/deflang-sample/blob/main/GUIDE.md) | writing programs in def-lang |
| [deflang-editor](https://github.com/Pedram-A-Keyvani/deflang-editor) | the VS Code extension |

## Working on the kernel

| Folder | Holds |
|---|---|
| `src/` | the kernel: lines, `use`, entries and hooks, the tree, kinds, C |
| `runtime/` | what every app carries: values, memory, errors |
| `tests/` | programs with the output they must give |

- `make check` runs every test program, the package checks, and every `// Example:` line in
  deflang-lib. It also fails if an app leaves memory unfreed.
- Run it with clang too: `make clean`, then `CC=clang make check`.
- To run under the memory checkers:
  `DEFLANG_CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all" make check`.

## Not there yet

- Kinds are not followed into lists and tables.
- Packages have no `update` or `tidy` command.
- Capital letters: `in upper case` and `in lower case` change English letters only.
