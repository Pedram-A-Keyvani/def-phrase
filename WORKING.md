# Working on the compiler

## How a program becomes an app

1. The language, from a library, makes a line of each sentence, and its reader makes a tree of calls of them.
2. The kernel works out which kind of value is where, makes a copy of each word for each kind, and writes plain C.
3. It shows what each word needs and proves, from what is known before each line.
4. The C compiler makes the app.

Step 2 is what makes the app fast, and it is the same for every language.

| Folder | Holds |
|---|---|
| `src/` | the kernel: lines, `resources`, entries and hooks, the tree, kinds, proofs, C |
| `runtime/` | what every app carries: values, memory, errors |
| `tests/` | the tests, and the small language they are told in |

## Guidelines

A new behavior is [a library's](KERNEL.md#add-to-the-language). The compiler changes for an error, for speed, or for a gap that keeps
libraries from adding one.

1. **The kernel knows four words:** `resources`, `language`, `statement` and `mistake`
   ([KERNEL.md](KERNEL.md)). Every other word, `def`, `say`, `is` and `+` too, comes from a library.
2. **A file sees what it uses:** its own words, and those of its `resources`; not what those use in turn.
   Two files may use each other. A file does not use itself.
3. **C is the one body the kernel reads**, because C is what it writes. A language reads any other.
4. **Hooks run only while compiling.** The app holds only what the program asks for.
5. **Speed comes first.** A change that makes an app slower is not merged. Compile time comes after that.
6. **What libraries rest on stays:** [the list](KERNEL.md#what-stays-as-it-is).

## C as a story

Someone who opens a file should follow it without reading the others. [`src/load/`](src/load/load.c),
[`src/kinds/`](src/kinds/kinds.c), [`src/proofs/`](src/proofs/proofs.c), [`src/follows/`](src/follows/follows.c), [`src/write/`](src/write/write.c) and [`src/packages/`](src/packages/packages.c) are written so; the older files follow as they are
changed.

1. **The file opens with what it is about,** an example where there is one. Its parts come in the order they build on each other, and the
   function that tells the whole comes last in each.
2. **A function tells or does.** It names the steps, or is one small step. Most fit in ten lines, and none needs more than forty.
3. **One step a line.** An empty line goes between the parts of a story.
4. **A name says what happens:** `none_open`, `take_name`. A comment says why, or what is not seen from the code.
5. **Each file owns what it knows.** Its header has the few things others may ask; the rest is `static`.
6. **No bare `true` or `false` in a call** that does not say what it means: a named choice, `WITH_ITS_PARTS`, or two functions.
7. **It stays plain C.** No macros that hide what runs, no calls through pointers but for hooks, and nothing slower: measure.

## Tests

```console
make check
```

Nothing else is needed: the tests are told in [tiny](tests/tiny/README.md), a language of a few words made of the kernel's four alone.

| In `tests/` | Tests |
|---|---|
| `programs/` | what a program says, or the error it stops with; [run.sh](tests/run.sh) says what may be beside one. It fails when an app leaves memory unfreed |
| [packages.sh](tests/packages.sh) | packages, chapters and versions |
| [pages.py](tests/pages.py) | that KERNEL.md has every word and fact of the kernel, and that its examples give what it says |
| [ready.sh](tests/ready.sh) | the compiler, as on a computer that never had it |

They run side by side; `PARTS=1 make check` runs the programs one after another.

| To test with | Run |
|---|---|
| clang | `make clean`, then `CC=clang make check`: it refuses C that an older gcc lets pass |
| the memory checkers | `sh tests/all.sh memory`: every test program, stopped where it reads or writes outside its memory |
| what a try leaves | `make CFLAGS="-std=gnu17 -O2 -DEACH_CHANGE"`, then `make check`: the compiler stops when a try changed what `changes` was not told of |
| a Mac or Windows | the workflow **Mac** or **Windows**, under Actions, on any branch |
| a large library | `sh ../def-phrase-lib/tests/all.sh`, with [def-phrase-lib](https://github.com/Pedram-A-Keyvani/def-phrase-lib) beside this folder |

Test with the large library before a release, and when kinds, proofs or the C change: it has hundreds of programs, and each of its words is
an example.
