# The kernel

The kernel is the part of deflang that every language shares. It reads `use` and five words
for declaring entries, and it turns a tree of calls into C. Everything else, including def-lang
itself, comes from libraries.

Every example on this page is a test (`tests/programs/doc-*.def`), so the outputs shown are real.

## The six words

| Word | Declares |
|---|---|
| `use` | the files whose words and entries this file can use |
| `language` | a way to start a word, like `def` or `machine` |
| `modifier` | a word written before a language, like `naming` in `naming def` |
| `flag` | something written in `[...]` after a language, like `def[for ...]` |
| `statement` | a line of its own kind, like `cshared` |
| `mistake` | a common mistake, and the message for it |

The last five are **entries**. What an entry does is said by its **hooks**.

## Guidelines

1. **Write a hook with facts first.** `WORD["naming"] is true` is done by the kernel itself, with
   nothing run or compiled.
2. **Use def-lang for more**, when a hook must decide something. It runs while compiling.
3. **Use C only when you must**, for example to make new lines or to write a reader.
4. **Put library behaviour in a library.** Change the kernel only for something no hook can do.
5. **Never make the app slower.** Hooks cost compile time, never app time.
6. **Give every entry a comment and a test.**

## Entries, one example each

### language

A language says who reads a word's body. `recipe` is read like `def`:

```
use lib/languages/def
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

`machine` says `WORD["reads"] is "c"`: its body is C, which the kernel reads itself.

```
use lib/languages/def
use lib/languages/machine
use lib/console

machine square NUMBER
    given int gives int
        return NUMBER * NUMBER;

say square 7
```

Output: `49`

### modifier

A modifier changes the word that follows it. Here `changes` makes the word's first place a
variable that gets what the word gives:

```
use lib/languages/def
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

### flag

A flag is written in `[...]` after the language. Here `keep` makes `KM` part of the phrase,
not a place:

```
use lib/languages/def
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

### statement

A statement is a line that is not a word. Here the lines under `helpers` are C that the file's C
words share:

```
use lib/languages/def
use lib/languages/machine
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

### mistake

A mistake says what a wrong line meant:

```
use lib/languages/def
use lib/console

mistake print WORDS
    write say WORDS
    because def-lang shows a value with `say`

print 5
```

The compiler stops with:

```
doc-mistake.def, line 8: def-lang shows a value with `say`: `say 5`
    print 5
    ^^^^^
    did you mean:
      say 5
```

## Hooks

| Hook | Entry | Runs when | Written in |
|---|---|---|---|
| `hook define` | language, modifier, flag | a word is made | facts, def-lang or C |
| `hook body` | language | a word's body is known | def-lang (writes the body) or C |
| `hook line` | statement | its line is read | facts or C |
| `hook read` | language | a word's body is read into a tree | C |
| `hook lines` | language | a program's own lines are read into a tree | C |
| `hook done` | language | a tree is made, to check or change it | C |
| `hook command` | language | `deflang COMMAND` is one the kernel does not know | C |

Other lines under an entry:

| Line | Entry | Means |
|---|---|---|
| `words PATTERN` | statement, flag, mistake | how it is written, when that is not its name |
| `write LINE` | mistake | what was meant |
| `because TEXT` | mistake | why |

When a word is made, the hooks run in order: the language's, then the modifiers', then the
flags'.

## Facts

A fact line is `WORD["FACT"] is VALUE` or `add VALUE to WORD["FACT"]`. VALUE is a number, a text,
`true`, `false`, or a place of the entry, like `NAMES`.

**A word's facts:**

| Fact | Values | Means |
|---|---|---|
| `reads` | a language's name, like `"def"` | that language's reader reads the body; the file the entry is written in must see it, so the `language recipe` example above has `use lib/languages/def` |
| | `"c"` | the body is C, under `given` lines |
| | `"nothing"` | the word has no body |
| `naming` | `true`, `false` | the first place is a variable that gets what the word gives |
| `blocks` | `true`, `false` | the lines under a line can be the word's last place |
| `literal` | capital words | these are part of the phrase, not places |
| `inside` | words | this phrase goes inside phrases with these words |
| `one for each` | `"NAMES in [a b, c d]"` | the word is made once for each item |
| `does` | `set`, `choose`, `each`, `repeat`, `while`, `rule` | one of the six forms below |

**A statement line's facts:**

| Fact | Value | Means |
|---|---|---|
| `shared c` | `true` | the lines under it are C the file's words share |
| `hook c` | `true` | the lines under it are C the file's hooks share |
| `shares` | `true` | `NAME is VALUE` after it is a variable the file's words share |
| `prefer`, `prefer below` | file names | which file's word to take when two are written alike |
| `prefer within`, `part` | file names, a place | the same, for words in brackets |

### The six forms

Six things cannot be ordinary words, because part of the line waits, a variable is set, or a word
ends. The kernel writes their C itself. A library gives them their phrases, as deflang-lib's
[forms.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/forms.def) does:

```
kernel set NAME is VALUE
kernel choose VALUE if QUESTION otherwise OTHER
kernel each for each ITEM in ITEMS : BODY
kernel repeat repeat COUNT times : BODY
kernel while repeat while QUESTION : BODY
kernel rule ACTION when QUESTION
```

Another phrase is one more line: `kernel set let NAME be VALUE`.

## A new language

There are two ways to add a whole language.

**1. Write its body as def-lang, while compiling.** A `hook body WORD` in def-lang gets the body
in `WORD["text"]` and the places in `WORD["places"]`, and adds def-lang lines to `WORD["lines"]`.
deflang-lib's [template.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/template.def)
does this:

```
use lib/languages/def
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

While compiling, the body becomes one def-lang line that joins the text and the values. The app
is as fast as if you had written that line yourself.

**2. Bring a reader, in C.** This is how def-lang itself is made
([languages/def.def](https://github.com/Pedram-A-Keyvani/deflang-lib/blob/main/languages/def.def)):

| Hook | def-lang's |
|---|---|
| `hook read` | reads a word's lines into a tree |
| `hook lines` | reads a program's own lines |
| `hook command` | `deflang read`, `check`, `find` and `index` |

A program's own lines are read by the language with `hook lines` that the program uses.

## Hooks in C

A C hook is the body of `void hook(Hook *self)`, written against [src/deflang.h](src/deflang.h).

| Field | Is |
|---|---|
| `self->word` | the word being made (NULL for a statement) |
| `self->before` | the word made before it |
| `self->phrase` | the phrase as written; a hook may change it |
| `self->line` | the line being read |
| `self->args[0]` ... `[7]` | what the places of `words` took |
| `self->replace` | lines to read instead of this one |
| `self->declined` | set to `true` in a statement: "this line is not mine" |
| `self->lines`, `self->scope` | `hook read`, `hook lines`: the lines to read, and the names they see |
| `self->read` | `hook read`, `hook lines`: the tree, one `Statement` per line |
| `self->body` | `hook done`: the tree that was made |
| `self->status` | `hook command`: what the command exits with |
| `self->program` | everything the kernel knows |

Useful functions: `line_of(self->line, "text")` makes a line, `push(&list, item)` adds to a list,
`form("%s!", text)` makes a text, and `fail(self->line, "message")` stops with an error.

- Never free memory in a hook.
- Hooks are compiled once and kept in `~/.cache/deflang`.
- C that a file's hooks share goes under deflang-lib's `c for hooks`, above the entries. It can
  `#include` files from the file's folder:

```
c for hooks
    #include "def/read.c"
```

This statement reads its own line twice:

```
use lib/languages/def
use lib/console

statement twice
    words twice WORDS
    hook line
        push(&self->replace, line_of(self->line, self->args[0]));
        push(&self->replace, line_of(self->line, self->args[0]));

twice say 5
```

Output: `5`, then `5`.

## The language while compiling

A file with `use lib/kernel as self` can read the language as a table while compiling:

| Key | Holds |
|---|---|
| `self["words"]` | every word, by its phrase: `naming`, `blocks`, `language` |
| `self["languages"]`, `["modifiers"]`, `["statements"]`, `["flags"]` | the entries, by name |
| `self["last word"]` | the word made before this one |
| `self["definition"]` | the word being made (`WORD` in a hook) |
| any other key | your own values |

## Reserved

- `use`, and `language`, `modifier`, `statement`, `flag`, `mistake` at the start of a line
- under an entry: `words`, `hook ...`, `write`, `because`
- under a C word: `given`, `gives`, `answers`
- `"c"` as a value of `reads`
- `kernel` as a package name, and `A0` to `A7` as place names
- `( ) [ ] ,` are never part of a phrase; `:` only in a loop

`def`, `machine`, `is` and `say` are not reserved. Neither is def-lang.

## Changing the kernel

Change the kernel only for a new form, like the six, that no hook can make.

1. `src/deflang.h`: add the form to `Does` and a node to `What`.
2. `src/words.c`: its name in `DOES[]`, and its places in `takes_right`.
3. `src/kinds.c` and `src/emit.c`: its kinds and its C.
4. deflang-lib: `language kernel NAME` in `languages/kernel.def`, its phrase in `forms.def`, and
   how def-lang reads it, in `languages/def/read.c`.
5. Tests for it, then `make check`, with gcc and with clang.
6. The C of every other test must not change. Time a few programs before and after.
