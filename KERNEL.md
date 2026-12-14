# The kernel

The kernel is the part of the compiler that reads a file before any library word is known. It
knows very little on purpose: every word a program is written with (`def`, `machine`, `naming`,
`cshared`, `[for ... in ...]`, even `is` and `for each`) is declared in a library, most of them in
[deflang-lib](https://github.com/Pedram-A-Keyvani/deflang-lib). This page says what the kernel reads, which names it keeps for itself,
and how to add to the language: first in a library, which is almost always enough, then in the
kernel's C, for the rare thing a library cannot do.

Contents:

1. [What the kernel reads](#1-what-the-kernel-reads)
2. [Entries and their hooks](#2-entries-and-their-hooks)
3. [Reserved words and keys](#3-reserved-words-and-keys)
4. [Facts a hook sets](#4-facts-a-hook-sets)
5. [The body of a C word: `given`, `gives`, `answers`](#5-the-body-of-a-c-word-given-gives-answers)
6. [Hooks in C](#6-hooks-in-c)
7. [`self`: the kernel while compiling](#7-self-the-kernel-while-compiling)
8. [Extending the language in a library](#8-extending-the-language-in-a-library)
9. [Extending the kernel itself](#9-extending-the-kernel-itself)

## 1. What the kernel reads

A line at the top level of a file is one of these, tried in this order:

1. a line that reaches into the kernel, `NAME[...]`, when the file has `use kernel as NAME`
   (see [section 7](#7-self-the-kernel-while-compiling));
2. an **entry**: a line starting with `language`, `modifier`, `statement`, `flag` or `mistake`;
3. a **definition**: modifiers, then a language, then flags in `[...]`, then a phrase
   (`naming def NAME shouted`, `machine[level 2] VALUE is nothing`);
4. a **statement** some library declared (`cshared`, `shared total is 0`, `prefer lib/math`);
5. `use`;
6. in a program, a line of the program. A library holds words only, so there it is an error.

So the kernel itself reads only `use` and the five entry words. Everything else is an entry that a
file declared, and the file must `use` the file that declares it, or declare its own.

The words found, the kernel reads the bodies, works out the kinds of every value
(`src/kinds.c`) and writes C (`src/emit.c`). Six forms it cannot leave to a library, because part
of the line waits, a name is set, or a word ends: **set**, **choose**, **each**, **repeat**,
**while** and **rule**. A library gives them their phrases (`deflang-lib/forms.def`), declared
with the languages of `deflang-lib/languages/kernel.def`.

| File | What it does |
|---|---|
| `src/source.c` | splits a file into lines, with the lines indented under each |
| `src/words.c` | `use`, entries, hooks, definitions, `self` |
| `src/hooks.c` | compiles C hooks into a shared library, kept in the cache |
| `src/comptime.c` | runs def-lang while compiling, in a child process |
| `src/views.c` | `self` as each file sees it |
| `src/read.c` | reads each line as words: which phrase, which places |
| `src/kinds.c` | what kind of value can be where |
| `src/emit.c` | writes the C |

## 2. Entries and their hooks

An entry is declared by its kind and its name. The name of a statement, flag or mistake is how it
is written, with names in capitals for the places that take words:

```
statement prefer FILES
flag for NAMES in ITEMS
mistake if
    words if QUESTION
```

These lines can be under an entry:

| Line | Entries | What it means |
|---|---|---|
| `words PATTERN` | statement, flag, mistake | how it is written, when its name is not. Each name in capitals takes the words up to the next word of the pattern. 8 names at most. |
| `hook define` | language, modifier, flag | runs when a word is made, before its phrase is read |
| `hook body` | language | runs when the lines below a word are known. Always C. |
| `hook line` | statement | runs when its line is read. A statement must have one. |
| `write LINE` | mistake | what a line written as its `words` means, with what the names took written in |
| `because TEXT` | mistake | why, said before LINE. A mistake must have both. |

A hook is written in one of two ways:

- `hook define` or `hook line` alone, with **C** below it: the body of `void hook(Hook *self)`
  ([section 6](#6-hooks-in-c)).
- `hook define WORD` or `hook line LINE`, with **def-lang** below it. WORD is the table of the
  word being made, LINE the table of the statement's line. Any name in capitals will do.

**When hooks run.** For `naming machine[level 2] PHRASE`, the kernel makes a new word and runs the
language's `hook define`, then each modifier's from the left, then each flag's. Then it reads the
phrase, which a hook may have changed. When the lines below are known, it runs the language's
`hook body`. A statement's `hook line` runs when its line is read, wherever it is.

**When a mistake is said.** When a line cannot be read, the kernel tries every mistake whose file
the line's file uses. If the line is written as the mistake's `words`, and its `write LINE` with
the taken words filled in can be read, the error says `because` and that line.

**Where an entry reaches.** An entry reaches the file that declares it and the files that `use`
that file, one step, like words.

## 3. Reserved words and keys

| Name | Reserved for |
|---|---|
| `use` | `use FILE`, `use FILE as NAME`, `use NAME from FILE`: read by the kernel |
| `language`, `modifier`, `statement`, `flag`, `mistake` | the start of an entry, at the start of a line |
| `words`, `hook define`, `hook body`, `hook line`, `write`, `because` | the lines under an entry |
| `kernel` | the kernel's own package name: `use kernel`, `use lib/kernel as self`. No package may be called so. |
| `A0` ... `A7` | the places of a word, as C hooks see a pattern. Do not name a place so. |
| `(` `)` `[` `]` `,` | group a line. Never part of a phrase. |
| `:` | puts a loop's lines after it. Part of a phrase only for `kernel each`, `kernel repeat` and `kernel while`. |
| `?` at the end of a line | asks a question, with the lines to run indented under it |
| `[...]` after a language | the flags of a definition |
| `given`, `gives`, `answers` | the lines under a word whose body the kernel reads as C versions ([section 5](#5-the-body-of-a-c-word-given-gives-answers)) |
| `NAME[...]` | a line that reaches into the kernel, where the file has `use kernel as NAME` |

Not reserved: `def`, `machine`, `naming`, `cshared`, `shared`, `prefer`, `from`, `is`, `for each`,
`if`, `when`. They are entries and phrases of deflang-lib. A program that does not use
deflang-lib's `languages` folder can call its words anything.

## 4. Facts a hook sets

A hook in def-lang whose lines only set facts is done by the kernel itself, with no C compiled and
nothing run. A line sets a fact in one of two ways:

```
WORD["FACT"] is VALUE
add VALUE to WORD["FACT"]
```

VALUE is a number, a text, `true`, `false`, or a name in capitals of the entry's `words`. That
name is written as what it took, in a text too: `"NAMES in ITEMS"`.

### The facts of a word (`hook define WORD`)

| Fact | Values | What the kernel does with it |
|---|---|---|
| `does` | `def`, `c`, `set`, `choose`, `each`, `repeat`, `while`, `rule` | what the word is: lines of def-lang, C, or one of the six forms the kernel does itself |
| `reads` | `nothing`, `words`, `versions` | how its body is read: no body, def-lang lines, or C versions under `given` lines |
| `naming` | `true`, `false` | its first place is the name of a variable, which gets what the word gives |
| `blocks` | `true`, `false` | the lines below its use can be its last place |
| `literal` | words, with spaces between | words in capitals that are part of the phrase, not places. `add` adds; `is` replaces. |
| `inside` | words, with spaces between | words whose phrases this one goes inside, where the kinds cannot tell (`hundred` inside `thousand`) |
| `one for each` | `"NAMES in [a b, c d]"` | the line is read once for each item, with NAMES written as its words. Only `is`. |

A word that `does` one of the six forms must have their places:

| `does` | Shape | Places |
|---|---|---|
| `set` | `NAME is VALUE` | 2 |
| `choose` | `VALUE if QUESTION otherwise OTHER` | 3 |
| `each` | `for each ITEM in ITEMS`, and the lines after a colon or below | 2 or 3 |
| `repeat` | `repeat COUNT times`, and the lines | 1 or 2 |
| `while` | `repeat while QUESTION`, and the lines | 1 or 2 |
| `rule` | `ACTION when QUESTION` | 2 |

### The facts of a statement's line (`hook line LINE`)

| Fact | Value | What the kernel does with it |
|---|---|---|
| `shared c` | `true` | the lines below are C that the library's words share, written at the top of the C file (`cshared`) |
| `shares` | `true` | `NAME is VALUE` after the statement's first word is a name the words share while the app runs (`shared`) |
| `prefer` | the files, in a text | where two words are written alike, the lines after it in its block take these files' first. Only in a program or a word. |
| `prefer below` | the files | the same, for the lines under it |
| `prefer within` | the files | the same, for the words in brackets on a line, with `part` |
| `part` | a name of `words` | the words that `prefer within` is for: `( PART from FILES )` |

Any other fact is an error: `a word has no fact ...` or `a statement's line has no fact ...`.

### A hook that does more

A hook in def-lang with any other line runs while compiling, as a program of its own, so its file
needs `use kernel`. It may read `self` ([section 7](#7-self-the-kernel-while-compiling)):

```
use lib/kernel as self

language describe alongside       // a def that names, as the word before does
    hook define WORD
        WORD["does"] is "def"
        WORD["reads"] is "words"
        WORD["naming"] is self["last word"]["naming"]
```

`tests/programs/hook-def-lang.def` has it whole, with the `use` lines it needs.

Only a `hook define` can do this. A statement's `hook line` in def-lang only sets facts; anything
more is C.

## 5. The body of a C word: `given`, `gives`, `answers`

A word with `reads` set to `versions`, in a language with no `hook body` of its own, has its body
read by the kernel. It is one or more versions, each a `given` line with its C below:

```
machine COUNT times TEXT
    given int, text gives text
        ...C...
    given value, value gives text or nothing
        ...C...
```

- `given` lists one kind for each place, in order: `value`, `int`, `float`, `text`, `list` or
  `table`. A word with no places writes `given nothing`.
- `gives` names the kind it makes: those, `range`, `bool` or `nothing`. Several kinds go with `or`
  between, and the value is then any. A version with no `gives` gives nothing: it is a step.
- The first version whose kinds fit the values is taken, while compiling when the kinds are known.
- In the C, the places go by their names in capitals.

An `answers` line lets the compiler answer a question while compiling when it knows the kinds, so
the app keeps only the part of a choice that is chosen:

| Line | Meaning | Places |
|---|---|---|
| `answers int or float` | true exactly when the value is one of these kinds (`nothing`, `bool`, `int`, `float`, `text`, `list`, `table`) | 1 |
| `answers and`, `answers or` | joins two such questions | 2 |
| `answers not` | turns one | 1 |
| `answers +`, `answers -` | for two whole numbers, C's `+` or `-` with a check for overflow, and without the check where both are sure to be small | 2 |

## 6. Hooks in C

A hook in C is the body of `void hook(Hook *self)`, written against [src/deflang.h](src/deflang.h),
which it includes with `<stdio.h>`, `<stdlib.h>` and `<string.h>`. The kernel compiles all the
hooks it has not compiled yet into one shared library, in `~/.cache/deflang` (or `DEFLANG_CACHE`),
named by a hash of the C and of `deflang.h`. A library whose hooks have not changed costs one
`dlopen`, and nothing at all in the app: hooks run only while compiling.

```c
typedef struct Hook {
    Program *program;    /* what the program keeps: words, shared C, its own lines */
    Line *line;          /* the header of a word, or the line of a statement */
    Word *word;          /* the word being made (a new one); NULL for a statement */
    Word *before;        /* the word made before it, or NULL */
    const char *phrase;  /* a word's phrase as written; a hook may change it */
    const char *args[8]; /* what the names in capitals of `words` took, in order */
    List replace;        /* lines to read in the place of `line` */
    bool in_program;     /* the line is in the program, not a library */
    bool declined;       /* a statement's hook: the line is not mine */
} Hook;
```

What a hook does, by field:

| To | Do |
|---|---|
| change the word | set `self->word->does`, `reads`, `naming`, `blocks`; push to `literal` or `inside` (the enums are `Does` and `BodyKind` in `deflang.h`) |
| change its phrase | set `self->phrase` to another text |
| read a line in its place | push lines to `self->replace`. Make one with `line_of(self->line, TEXT)`, or with `hook_substitute(self->line, 0, NAME, VALUE)` for the line with NAME written as VALUE |
| let another entry read the line | set `self->declined = true` (a statement only) |
| say what is wrong | `fail(self->line, "format", ...)`: the error, at the line, and the compiler stops |
| keep C for the app | push a line to `self->program->shared` |
| run a program line | push it to `self->program->main` |

Memory: `take`, `copy`, `form`, `add` and `push` allocate what lives until the compiler exits. Never
free it.

In `self->args`, a text loses its quotes: `twice say "hi"` gives `say hi`. Read `self->line->text`
when the quotes matter.

A statement in C, which reads its line twice:

```
use lib/console

statement twice
    words twice WORDS
    hook line
        push(&self->replace, line_of(self->line, self->args[0]));
        push(&self->replace, line_of(self->line, self->args[0]));

twice say 5          // says 5, then 5
```

A modifier and a flag in C (from `tests/programs/entries-own.def`):

```
modifier alongside              // naming, as the word before is
    hook define
        if (self->before) self->word->naming = self->before->naming;

flag foreach
    words foreach NAME of VALUES
    hook define
        char *values = copy(self->args[1], strlen(self->args[1]));
        for (char *value = strtok(values, " "); value; value = strtok(NULL, " "))
            push(&self->replace, hook_substitute(self->line, 0, self->args[0], value));
```

A C hook can reach anything the kernel keeps, so it can also break it. Prefer facts in def-lang;
reach for C when a hook must make lines or read the program.

## 7. `self`: the kernel while compiling

`use lib/kernel as NAME` (or `use lib/kernel`, which calls it `kernel`) gives a file the language as
a table while compiling. A line that starts with `NAME[` runs then, and so does a word that takes a
word as written and speaks of NAME.

| Key | What it is | Setting it |
|---|---|---|
| `["words"][PHRASE]` | every word: `naming`, `blocks`, `language` | changes `naming` and `blocks`, for this file and those that use it |
| `["languages"]`, `["modifiers"]`, `["statements"]`, `["flags"]` | the entries, by name | a new name set to an existing one is another name for it |
| `["last word"]` | the word defined last: `naming`, `blocks`, `language` | no effect |
| `["definition"]` | in a hook, or a modifier written as a def, the word being made: also `does`, `reads`, `literal` | changes it |
| any other key | yours | kept from one run to the next, and seen by the files that use this one |

`self` travels between the compiler and the child process as records, one to a line:
`DEPTH \t NAME \t KIND \t VALUE`, with KIND `t` (table), `l` (list), `s` (text), `i`, `f` or `b`.
`\\`, `\t` and `\n` in a value are a backslash, a tab and a line break. `src/words.c` writes the
kernel's sections (`state_of`) and takes them back (`take_back`); `src/views.c` keeps each file's
own keys.

## 8. Extending the language in a library

Almost every new thing is an entry in a library, with no change to the kernel. Pick the entry by
where the new thing is written:

| It is written | Declare a | Example in deflang-lib |
|---|---|---|
| at the start of a definition, saying what the body is | `language` | `languages/def.def`, `languages/machine.def` |
| before a language, changing the word | `modifier` | `modifiers/naming.def` |
| in `[...]` after a language | `flag` | `flags/for.def`, `flags/inside.def`, `flags/literal.def` |
| as a line of its own | `statement` | `statements/cshared.def`, `statements/from.def` |
| as a line someone writes by habit from another language | `mistake` | `forms.def`'s `if` |

The steps:

1. Put it in its folder, one file for each entry: `languages/`, `modifiers/`, `statements/` or
   `flags/`. A program may declare its own at its top instead.
2. Say what it does with facts in def-lang ([section 4](#4-facts-a-hook-sets)). If facts are not
   enough, write `hook define WORD` lines that read `self` (with `use kernel`), or a C hook.
3. Write a comment over it that says what it is for, and an `// Example:` line if it has one:
   `make check` in deflang-c runs every example.
4. Give it a test in `deflang-c/tests/programs`: `NAME.def` with `NAME.out`, or `error-NAME.def`
   with `error-NAME.err` for what it says when it is written wrong.
5. Say it in deflang-lib's `ENTRIES.md` and README.

A new phrase for one of the six forms is a library change too. `forms.def` has:

```
kernel set NAME is VALUE
kernel each for each ITEM in ITEMS : BODY
```

Another phrase is another line, like `kernel set let NAME be VALUE`, in a library that uses
`lib/languages`. The kernel checks that it has the form's places.

## 9. Extending the kernel itself

Change the kernel's C only for what no hook can do: a form where part of a line must wait, a name
is set, or a word ends, or the C the app is made of. Everything the kernel does it does in every
program, so the rule is strict: **nothing may run slower in the app**. Compile time does not
count.

Adding a form, like the six, takes these steps. Follow how `rule` was added; search for `RULE`.

1. **`src/deflang.h`.** Add the form to `Does` (after `RULE`), and a kind of node to `What` (after
   `RULE_LINE`).
2. **`src/words.c`.** Add its name to `DOES[]` and raise the count in `set_fact`'s `index_of(DOES,
   ...)`. In `takes_right`, add its shape, name and the least and most places. In `marks_right`,
   say whether it may have `:`.
3. **`src/read.c`.** In `fits`, say what its places take and what it gives (a step, or a value).
   In `role_of` and the checks after it, how it groups with what is around it. Where `alt->what` is
   set, make its node.
4. **`src/kinds.c`.** In the `switch` over `node->what`, the kinds its node gives and what its
   places must be.
5. **`src/emit.c`.** In the `switch` over `node->what`, the C it writes. Look at the C with
   `deflang c FILE`, and keep it what you would write by hand.
6. **`src/show.c`** and **`src/check.c`**, if `deflang read` or `deflang check` should say
   something about it.
7. **deflang-lib.** Declare `language kernel NAME` in `languages/kernel.def`, setting
   `WORD["does"]` and `naming` or `blocks` as it needs. Give it its phrase in `forms.def`.
8. **Tests.** A program in `tests/programs` for each way it is used, and an `error-*.def` for each
   error it can give. `make check` runs them all, and checks that the app frees every object. Run
   it with clang too: `make clean`, then `CC=clang make check`.
9. **Speed.** Compare the C that `deflang c` writes for the tests and for deflang-sample's apps
   before and after: what does not use the new form should not change at all. Time programs that
   loop a lot, seven runs each, before and after. Nothing that is slower is merged.
10. **Docs.** This page, the README's "What the compiler does itself", and deflang-lib's
    `ENTRIES.md`.

Adding a **fact**, for a thing a hook should be able to say, is smaller: a field in `Word` (or
`Program` for a statement's line), its name in `set_fact` or `set_said` in `src/words.c`, the code
that acts on it, and a line in [section 4](#4-facts-a-hook-sets). If a hook in def-lang should
read it from `self` too, write it in `facts()` in `src/words.c`.

Adding a **kind** for `given` and `gives` touches `read_versions` in `src/words.c`, the kinds in
`src/kinds.c`, and the runtime's tags in `runtime/`. That is a change to every value, so measure
it the same way.
