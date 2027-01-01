# For AI agents

def-phrase is a language told in sentences of plain English. This repository is its compiler, in C. It is not in your training
data: read, and let the compiler say what is wrong.

## Where to go

| You are asked to | Go to |
|---|---|
| write or change a program (`.def`) | [the page for that](https://github.com/Pedram-A-Keyvani/def-phrase-sample/blob/main/AGENTS.md) |
| add a word, a flag, a statement, a language or a command | [def-phrase-lib](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/AGENTS.md): not here |
| change the VS Code extension | [def-phrase-editor](https://github.com/Pedram-A-Keyvani/def-phrase-editor/blob/main/AGENTS.md) |
| fix an error of the compiler, or make it faster | here |

**Before you change `src/` for a new behavior, stop.** [Add to the language](KERNEL.md#add-to-the-language) lists what a library can
do without it. Change the kernel only when nothing there can, and then so that the next behavior like it is a library's.

## This repository

| Look in | For |
|---|---|
| [KERNEL.md](KERNEL.md) | what the kernel knows: entries, hooks, facts, and what stays as it is |
| [WORKING.md](WORKING.md) | how a program becomes an app, the guidelines, the tests |
| [PACKAGES.md](PACKAGES.md) | `package.txt`, chapters and versions |
| [`src/main.c`](src/main.c) | **where the compiler starts**: the way from a file to an app, and which folder does each step |
| [`src/source/`](src/source/source.c) | files as lines, lines as tokens, and how what is wrong is told. Its `source.c` says what each file does |
| [`src/load/`](src/load/load.c) | reading files: `resources`, entries, hooks, words. Its `load.c` says what each file tells, and `facts.c` has a row for each fact |
| [`src/kinds/`](src/kinds/kinds.c) | kinds: what can be where. Its `kinds.c` says what each file works out |
| [`src/proofs/`](src/proofs/proofs.c) | proofs: what always holds. Its `proofs.c` says what each file does |
| [`src/follows/`](src/follows/follows.c) | what follows from what is known. Its `follows.c` says how |
| [`src/hooks/`](src/hooks/hooks.c) | what libraries have the compiler do, in C and in def-phrase |
| [`src/write/`](src/write/write.c) | the C of an app. Its `write.c` says what each file writes |
| [`src/making/`](src/making/making.c) | the C becomes an app, which is kept. Its `making.c` says what each file does |
| [`src/commands/`](src/commands/commands.c) | what can be asked, and a command told in def-phrase. Its `commands.c` says what each file does |
| [`src/packages/`](src/packages/packages.c) | packages: reading `package.txt`, fetching, choosing versions. Its `packages.c` says what each file does |
| [`src/system/`](src/system/system.c) | files, memory, the cache, and what is asked of the system |
| `runtime/` | what every app carries |

## Rules

1. The kernel has four words, `resources`, `language`, `statement` and `mistake`, and depends on nothing. No word of a library
   is named in `src/`.
2. No fixed lists of words, phrases or systems.
3. An app never gets slower. Compare the C (`def-phrase c`) and the instructions before and after.
4. What KERNEL.md says [stays as it is](KERNEL.md#what-stays-as-it-is) stays.
5. Nothing is hidden: what cannot be done is an error that says how to write it.
6. C is written [as a story](WORKING.md#c-as-a-story).

## Check

```console
make && make check
```

It needs no library: the tests are told in [tiny](tests/tiny/README.md). Never write one with the words of a library; those are in
def-phrase-lib, and `sh ../def-phrase-lib/tests/all.sh` runs them with this compiler. Do it when kinds, proofs or the C change. A test is `tests/programs/NAME.def` with `NAME.out` or `NAME.err`; the top of
[tests/run.sh](tests/run.sh) says what else may be beside it. An example in KERNEL.md is a test too.
