# tiny

A language for the tests of the compiler and the examples of [KERNEL.md](../../KERNEL.md), made of the kernel's four words and
nothing else. It is a book of chapters, as any library is:

| Chapter | Has |
|---|---|
| [language](language/language.def) | `word`, a word made of lines; `native`, a word whose body is C; and the reader of both, [read.c](language/read.c) |
| [words](words/words.def) | `say X`, `NAME is X`, `X then Y`, `if QUESTION` |
| [numbers](numbers/numbers.def) | `+`, `-`, `*`, `/`, `<`, `>`, `=` |
| [kernel](kernel/kernel.def) | what the compiler knows, for lines that run while compiling |
| [starter](starter/story.txt) | the first program of a new app |

A line is one phrase, as it is written: there are no sentences, no brackets and no second try. The first word that fits is taken: those that
start with a word of their own before those that start with a place, each in the order they are defined. That is enough to test a compiler, and no more is wanted here.
