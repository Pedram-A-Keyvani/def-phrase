# The kernel

This page explains what the kernel does, which words it keeps for itself, and how you can add
new kinds of words, and even new languages. Every example on this page is a real
program. The tests in `tests/programs/doc-*.def` run them, so the outputs shown here are what you
get.

## def-lang in one minute

A def-lang program is made of **words**. A word is a phrase, and the words in CAPITALS are its
**places**: they take values when the word is used.

```
use lib/languages
use lib/console
use lib/math

def double NUMBER
    NUMBER * 2

say double 21
```

Output:

```
42
```

- `use lib/console` lets the file use the words of a library file, [console.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/console.def).
  Here that means `say`.
- `def double NUMBER` makes a new word. The indented lines under it are its body.
- `say double 21` uses two words: `double 21` gives 42, and `say` shows it.

The program is compiled to C, and then to an app.

## Nothing is built in

`say`, `*` and even `def` are not part of the kernel. They are all written in libraries.
[deflang-lib](https://github.com/Pedram-A-Keyvani/deflang-lib) is the standard one. Even
def-lang itself is a library: deflang-lib declares the language `def` in
[languages/def.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/languages/def.def), and the C that reads def-lang lines is in
[languages/def/](https://github.com/Pedram-A-Keyvani/deflang-lib/tree/main/languages/def).

The kernel is an umbrella for languages. Compiling a program goes like this:

```
lines of def-lang (or another language)
        │  the language's reader, from a library
        ▼
a tree of calls: words, numbers, texts, names, and six forms (set, choose, each, repeat, while, rule)
        │  the kernel: works out what kind of value is where, makes a copy of each word for each
        ▼  kind, and writes plain C
C, then an app
```

The app's speed comes from the second step, which is the same for every language.

The kernel knows only six words:

| Word | What it does |
|---|---|
| `use` | lets a file use the words of another file |
| `language` | declares a way to start a word, like `def` |
| `modifier` | declares a word written before a language, like `naming` in `naming def` |
| `flag` | declares something written in `[...]` after a language, like `def[for ...]` |
| `statement` | declares a line of its own kind, like [`cshared`](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/statements/cshared.def) |
| `mistake` | declares a common mistake, and the message the compiler shows for it |

The last five are called **entries**. Everything else in the language is made from them.

## Entries

### language: a new way to make words

A language says what kind of body a word has. Here is a language called `recipe` that works like
`def`:

```
use lib/console
use lib/math

language recipe
    hook define WORD
        WORD["reads"] is "def"

recipe double NUMBER
    NUMBER * 2

say double 21
```

Output: `42`

The lines under `hook define WORD` run each time a word is made with `recipe`. `WORD` is the new
word, and each line sets one **fact** about it. Here, `reads` is `def`: the body is read by the
reader of the language `def`, as def-lang lines.

deflang-lib's `machine` ([languages/machine.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/languages/machine.def)) is a language whose body is C:

```
use lib/languages
use lib/console

machine square NUMBER
    given int gives int
        return NUMBER * NUMBER;

say square 7
```

Output: `49`

`given int gives int` means "this C is for a whole number, and gives a whole number". A word can
have several `given` lines, one for each kind of value it takes. `machine` says
`WORD["reads"] is "c"`: C is the one kind of body the kernel reads itself, because C is what it
writes.

### A language whose body is something else

A language can turn its body into another language while compiling. deflang-lib's `template`
([template.def]({B}template.def)) has bodies of plain text:

```
use lib/languages
use lib/console
use lib/template

template welcome for NAME at NUMBER
    Dear NAME,
        your seat is "NUMBER".
    See you soon.

say welcome for "Ada" at 12
```

Output:

```
Dear Ada,
    your seat is "12".
See you soon.
```

Its `hook body WORD` runs while compiling. It gets the body as written in `WORD["text"]` and the
names of the places in `WORD["places"]`, and adds def-lang lines to `WORD["lines"]`. Here it
writes one line, `"Dear " NAME ","` and so on, which joins the parts of the text with the values.
That line becomes the body, so the app is exactly what you would get by writing the line yourself.
The app reads no text to fill in the places.

### modifier: a word before the language

A modifier changes the word being made. In this example, `changes` makes the word's first place a
variable, and the word stores its result in that variable:

```
use lib/languages
use lib/forms
use lib/console

modifier changes
    hook define WORD
        WORD["naming"] is true

changes def NAME becomes its name
    NAME

x is 5
x becomes its name
say x
```

Output: `x`

`x becomes its name` puts the text "x" into `x`. deflang-lib has the same modifier, called
`naming` ([modifiers/naming.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/modifiers/naming.def)).

### flag: something in brackets after the language

A flag is written in `[...]` right after the language. Its own places in CAPITALS take what is
written there. This flag says that some capital words are part of the phrase, not places:

```
use lib/languages
use lib/console
use lib/math

flag keep NAMES
    hook define WORD
        add "NAMES" to WORD["literal"]

def[keep KM] AMOUNT KM in meters
    AMOUNT * 1000

say 5 KM in meters
```

Output: `5000`

Without `[keep KM]`, `KM` would be a place too. In the hook, `"NAMES"` is replaced by what was
written for NAMES, here `KM`.

deflang-lib's `for` flag ([flags/for.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/flags/for.def)) makes one word for each item of a list:

```
use lib/languages
use lib/flags
use lib/console
use lib/math

def[for UNIT SIZE in [km 1000, cm 0.01]] AMOUNT UNIT in meters
    AMOUNT * SIZE

say 5 km in meters
say 250 cm in meters
```

Output:

```
5000
2.5
```

### statement: a line of its own kind

A statement is a line that is not a word. Its hook is `hook line` instead of `hook define`. This
one says that the lines under it are C, shared by the C words of the file:

```
use lib/languages
use lib/console

statement helpers
    hook line LINE
        LINE["shared c"] is true

helpers
    static long cube(long n) { return n * n * n; }

machine cube of NUMBER
    given int gives int
        return cube(NUMBER);

say cube of 3
```

Output: `27`

A hook can also be written in C. This statement reads its own line twice, without the word
`twice`:

```
use lib/console

statement twice
    words twice WORDS
    hook line
        push(&self->replace, line_of(self->line, self->args[0]));
        push(&self->replace, line_of(self->line, self->args[0]));

twice say 5
```

Output:

```
5
5
```

`words twice WORDS` says how the statement is written. Its places in CAPITALS take words.
In C, `self->args[0]` is what WORDS took, here `say 5`.

### mistake: a better error message

A mistake describes how people often write something wrong, and what they meant:

```
use lib/console

mistake print WORDS
    write say WORDS
    because def-lang shows a value with `say`

print 5
```

The compiler stops with:

```
doc-mistake.def, line 7: def-lang shows a value with `say`: `say 5`
    print 5
    ^^^^^
    did you mean:
      say 5
```

The message is shown only if the line cannot be read, and only if `say 5` can be read.

## The lines under an entry

| Line | Used by | Meaning |
|---|---|---|
| `words PATTERN` | statement, flag, mistake | how it is written, when that is not its name |
| `hook define` | language, modifier, flag | runs when a word is made |
| `hook body` | language | runs when the body of a word is known; `hook body WORD` in def-lang can write the body |
| `hook read` | language | reads a word's body into a tree (C) |
| `hook lines` | language | reads a program's own lines into a tree (C) |
| `hook done` | language | runs when a body's tree is made, to check or change it (C) |
| `hook command` | language | runs `deflang COMMAND ...` for the commands the kernel does not know (C) |
| `hook line` | statement | runs when the line is read (a statement must have one) |
| `write LINE` | mistake | what was meant |
| `because TEXT` | mistake | why; shown in the message |

When a word is made with `changes def[keep KM] ...`, the hooks run in the order they are written:
first the language's (`def`), then the modifiers' (`changes`), then the flags' (`keep`).

An entry can be used in the file that declares it, and in the files that `use` that file.

### What a reader is

`def` has all four of the C hooks a reader can have:

| Hook | What `def`'s does |
|---|---|
| `hook read` | reads the def-lang lines under a word into a tree |
| `hook lines` | reads a program's own lines, the same way |
| `hook command` | `deflang read`, `check`, `find` and `index` |
| `hook done` | (none: a language that borrows def's reader can add its own) |

A program's own lines are read by the language with `hook lines` that the program's file uses.
If it uses none, the kernel says which `use` it needs.

## Facts

The lines of a hook in def-lang set facts, like `WORD["naming"] is true` or
`add "KM" to WORD["literal"]`. The value can be a number, a text, `true`, `false`, or a place of
the entry, like `NAMES`.

**Facts of a word** (`hook define WORD`):

| Fact | Values | Meaning |
|---|---|---|
| `reads` | a language's name, like `def` | that language's `hook read` reads the body |
| | `c` | the body is C, under `given` lines |
| | `nothing` | the word has no body |
| `does` | `set`, `choose`, `each`, `repeat`, `while`, `rule` | one of the six forms the kernel writes itself (see below) |
| `naming` | `true` or `false` | the first place is a variable that gets what the word gives |
| `blocks` | `true` or `false` | the indented lines under a line can be the word's last place |
| `literal` | capital words | these capital words are part of the phrase, not places |
| `inside` | words | this word's phrase goes inside phrases with these words (`two thousand three hundred` is `two thousand (three hundred)`) |
| `one for each` | `"NAMES in [a b, c d]"` | make the word once for each item, like the `for` flag |

**Facts of a statement's line** (`hook line LINE`):

| Fact | Value | Meaning |
|---|---|---|
| `shared c` | `true` | the lines under it are C that the file's C words share |
| `shares` | `true` | `NAME is VALUE` after it makes a variable all the file's words share |
| `prefer` | file names | when two words are written alike, the next lines use these files' first |
| `prefer below` | file names | the same, for the lines under it |
| `prefer within` with `part` | file names, a place | the same, for words in brackets: `(2 + 5 from lib/math)` |
| `hook c` | `true` | the lines under it are C that the hooks of the file share (deflang-lib's `c for hooks`) |

### The six forms

Six things cannot be ordinary words, because part of the line waits, a variable is set, or a word
ends. The compiler writes their C itself, and a library gives them their phrases. deflang-lib's
[forms.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/forms.def) does it like this:

```
kernel set NAME is VALUE
kernel choose VALUE if QUESTION otherwise OTHER
kernel each for each ITEM in ITEMS : BODY
kernel repeat repeat COUNT times : BODY
kernel while repeat while QUESTION : BODY
kernel rule ACTION when QUESTION
```

`kernel set` is a language (from [languages/kernel.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/languages/kernel.def)) with `does` set to `set`, and
`NAME is VALUE` is the phrase. To write `let x be 5` instead, a library could add:

```
kernel set let NAME be VALUE
```

Each form needs its own number of places: `set` 2, `choose` 3, `each` 2 or 3, `repeat` 1 or 2,
`while` 1 or 2, `rule` 2.

## Hooks that do more than set facts

A hook in def-lang can also read the language while compiling. Its file must have
`use lib/kernel as NAME`; then `NAME[...]` is the language as a table. This language makes a
`def` that names a variable if the word before it does:

```
use lib/languages
use lib/forms
use lib/console
use lib/tables
use lib/modifiers
use lib/joined
use lib/kernel as self

language def alike
    hook define WORD
        WORD["reads"] is "def"
        WORD["naming"] is self["last word"]["naming"]

naming def NAME becomes its name
    NAME
def alike NAME shouted
    NAME "!"

x is 0
x becomes its name
x shouted
say x
```

Output: `x!`

What the table holds:

| Key | Holds |
|---|---|
| `self["words"]` | every word, by its phrase, with `naming`, `blocks` and `language` |
| `self["languages"]`, `["modifiers"]`, `["statements"]`, `["flags"]` | the entries, by name |
| `self["last word"]` | the word made before this one |
| `self["definition"]` | the word being made (`WORD` in a hook is this) |
| any other key | your own values, kept while compiling |

## Hooks in C

A hook in C is the body of a function, `void hook(Hook *self)`. `self` holds:

| Field | What it is |
|---|---|
| `self->word` | the word being made (NULL in a statement) |
| `self->before` | the word made before it |
| `self->phrase` | the word's phrase as written; a hook may change it |
| `self->line` | the line being read |
| `self->args[0]` ... `[7]` | what the places of `words` took |
| `self->replace` | lines to read instead of this one |
| `self->program` | everything the compiler knows |
| `self->declined` | set it to `true` in a statement to say "this line is not mine" |
| `self->lines`, `self->scope` | `hook read` and `hook lines`: the lines to read, and the names they see |
| `self->read` | `hook read` and `hook lines`: put the tree here, one `Statement` for each line |
| `self->body` | `hook done`: the tree that was made |
| `self->status` | `hook command`: what the command exits with |

Useful functions, all in [src/deflang.h](src/deflang.h):

| Function | Does |
|---|---|
| `line_of(self->line, "text")` | makes a new line |
| `hook_substitute(self->line, 0, "NAME", "value")` | a copy of the line, with NAME written as value |
| `push(&list, item)` | adds to a list |
| `form("%s!", text)` | makes a text, like `sprintf` |
| `fail(self->line, "message")` | stops with an error at the line |

Never free memory in a hook: the compiler keeps everything until it exits. A hook runs only while
compiling, never in the app. It is compiled once and kept in `~/.cache/deflang`.

Use C only when facts are not enough, for example to make new lines.

C that several hooks of a file share goes under deflang-lib's `c for hooks`, above the entries. It
can include C files from the file's folder. This is how `def` gets its reader:

```
c for hooks
    #include "def/read.c"
    #include "def/find.c"
    #include "def/show.c"
    #include "def/check.c"
```

## Reserved words

These words and marks belong to the kernel. Do not use them for anything else.

- `use`, and the five entry words at the start of a line: `language`, `modifier`, `statement`,
  `flag`, `mistake`
- under an entry: `words`, `hook define`, `hook body`, `hook line`, `hook read`, `hook lines`,
  `hook done`, `hook command`, `write`, `because`
- `c` as the value of `reads`
- under a C word: `given`, `gives`, `answers`
- `kernel` as a package name
- `A0` to `A7` as place names
- `( ) [ ] ,` group a line, so they are never part of a phrase
- `:` is part of a phrase only in a loop (`each`, `repeat`, `while`)
- `?` at the end of a line asks a question

`def`, `machine`, `is`, `say` and `for each` are not reserved, and neither is def-lang itself. They come from [deflang-lib](https://github.com/Pedram-A-Keyvani/deflang-lib).

## How to add to the language

### First choice: in a library

Almost everything can be added as an entry in a library, without changing the compiler.

1. Choose the entry by where it is written:
   - starts a word → `language`
   - before a language → `modifier`
   - in `[...]` after a language → `flag`
   - a line of its own → `statement`
   - a common mistake → `mistake`
   - a whole language → `language` with `hook body WORD` that writes def-lang, or with its own
     reader (`hook read`, `hook lines`)
2. Put it in [deflang-lib](https://github.com/Pedram-A-Keyvani/deflang-lib), one file for each entry: [languages/](https://github.com/Pedram-A-Keyvani/deflang-lib/tree/main/languages),
   [modifiers/](https://github.com/Pedram-A-Keyvani/deflang-lib/tree/main/modifiers), [flags/](https://github.com/Pedram-A-Keyvani/deflang-lib/tree/main/flags) or [statements/](https://github.com/Pedram-A-Keyvani/deflang-lib/tree/main/statements). Or declare it at the top of your own program.
3. Write its hook with facts. If facts are not enough, read `self`, or write the hook in C.
4. Add a comment above it that says what it is for.
5. Add a test in `deflang-c/tests/programs`: `NAME.def` with the output it must give in `NAME.out`.
   Run `make check`.

### Last choice: in the compiler

Change the kernel's C only for a new form, like the six, that no hook can make. The rule: **the
app must not get slower.** Compile time does not matter.

Look at how `rule` was added (search for `RULE` in `src/`) and do the same:

1. `src/deflang.h`: add the form to `Does` and a node to `What`.
2. `src/words.c`: add its name to `DOES[]`, and its number of places to `takes_right`.
3. deflang-lib's [languages/def/read.c](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/languages/def/read.c): in `fits`, say what its places
   take and what it gives. This is def-lang's part: another language's reader makes the same
   node its own way.
4. `src/kinds.c`: the kinds of values it gives.
5. `src/emit.c`: the C it writes. Check it with `deflang c FILE`.
6. [deflang-lib](https://github.com/Pedram-A-Keyvani/deflang-lib): add `language kernel NAME` to [languages/kernel.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/languages/kernel.def),
   and its phrase to [forms.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/forms.def).
7. Tests in `tests/programs`, for how it is used and for each error. Run `make check`, then
   `make clean` and `CC=clang make check`.
8. Compare the C of the other tests before and after: it must not change. Time programs that loop
   a lot, before and after.
9. Update this page.

A new fact is smaller: add a field to `Word` in `src/deflang.h`, accept its name in `set_fact`
(or `set_said` for a statement) in `src/words.c`, use it where it matters, and add it to the
tables above.
