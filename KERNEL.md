# The kernel

The kernel is the part of deflang that every language shares. It reads `use` and five words
for declaring entries, and it turns a tree of calls into C. Everything else, including def-lang
itself, comes from libraries.

Every example on this page is a test (`tests/programs/doc-*.def`), so the outputs shown are real.
The examples use a library called `lib` for everyday words such as `say`, `+` and `def`.

## The six words

| Word | Declares |
|---|---|
| `use` | the files whose words and entries this file can use |
| `language` | a way to start a word, like `def` or `machine` |
| `modifier` | a word written before a language, like `naming` in `naming def` |
| `flag` | something written in `[...]` after a language, like `def[inside ...]` |
| `statement` | a line of its own kind, which is not a call of a word |
| `mistake` | a line that is often written wrong, and the message for it |

The last five are **entries**. What an entry does is said by its **hooks**, and most hooks only
set **facts**: `WORD["FACT"] is VALUE`.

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

A language says who reads a word's body. `recipe` is read like `def`, because its hook sets the
FACT `"reads"` to `"def"`:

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

`machine` sets `WORD["reads"]` to `"c"`: its body is C, which the kernel reads itself.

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

A modifier is written before a language and changes the word that follows it. Here `changes`
sets `WORD["naming"]`, so the word's first place is a variable that gets what the word gives:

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

A flag is written in `[...]` after the language. Here `keep` adds to `WORD["literal"]`, so `KM`
is part of the phrase, not a place:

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

A statement is a line that is not a call of a word. Its `hook line` runs when such a line is
read. Here the lines under `helpers` become C that the file's C words share, because the hook sets
`LINE["shared c"]`:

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

A mistake teaches the compiler a line that people often write wrong. It has no hook. It says how
the wrong line looks (its name, or `words`), what it should be (`write`), and why (`because`).
When a line looks like that and no word reads it, the compiler stops with the reason and the
line as it should be, with the places filled in:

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

## What goes under an entry

An entry's name is how it is written: `statement helpers` is written `helpers`, and
`mistake print WORDS` is written `print` and then anything. The lines under it are these:

| Line | In | Means |
|---|---|---|
| `words PATTERN` | statement, flag, mistake | how it is written, when that is not its name: `statement twice` with `words twice WORDS`, below |
| `write LINE` | mistake | the line as it should be, with the same places |
| `because TEXT` | mistake | why, said in the error |
| `hook ...` | language, modifier, flag, statement | what it does, below |

### Hooks

| Hook | In | Runs when | Written in |
|---|---|---|---|
| `hook define WORD` | language, modifier, flag | a word is made | facts, or def-lang |
| `hook define` | language, modifier, flag | a word is made | C |
| `hook body WORD` | language | a word's body is known | def-lang, which writes the body |
| `hook body` | language | a word's body is known | C |
| `hook line LINE` | statement | its line is read | facts, or def-lang |
| `hook line` | statement | its line is read | C |
| `hook read` | language | a word's body is read into a tree | C |
| `hook lines` | language | a program's own lines are read into a tree | C |
| `hook done` | language | a tree is made, to check or change it | C |
| `hook command` | language | `deflang COMMAND` is one the kernel does not know | C |

With a NAME in capitals (`WORD`, `LINE`), the hook is written in def-lang and NAME is the table
of the word or the line. Without one, it is C. When a word is made, the hooks run in order: the
language's, then the modifiers', then the flags'.

## Facts

A fact line is one of:

```
WORD["FACT"] is VALUE
add VALUE to WORD["FACT"]
LINE["FACT"] is VALUE
```

FACT is a name from the tables below. VALUE is a number, a text, `true`, `false`, or a place of
the entry, like `NAMES`. A hook of only fact lines is done by the kernel, with nothing compiled.

### A word's facts: `WORD["FACT"]`

| FACT | VALUE | Means |
|---|---|---|
| `"reads"` | a language's name, like `"def"` | that language reads the body. The file the entry is written in must `use` it |
| | `"c"` | the body is C, under `given` lines, and the kernel reads it |
| | `"nothing"` | the word has no body |
| `"naming"` | `true`, `false` | the word's first place is a variable, which gets what the word gives |
| `"blocks"` | `true`, `false` | the lines under a line can be the word's last place |
| `"literal"` | words | these words are part of the phrase, not places |
| `"inside"` | words | the phrase is read inside a longer phrase that has one of these words |
| `"one for each"` | `"NAMES in [a b, c d]"` | the word is made once for each item |
| `"does"` | `"set"`, `"choose"`, `"each"`, `"repeat"`, `"while"`, `"rule"` | one of the six forms below |

**`WORD["naming"]`.** A place is normally given a value. With this fact, the word's first place
takes a variable's name instead, and the variable gets what the word gives. In the modifier example
above, `x becomes its name` sets `x` to `"x"`. `NAME is VALUE` works the same way.

**`WORD["blocks"]`.** The lines indented under a line become the word's last place, so a word can
run them:

```
use lib/languages/def
use lib/languages/kernel
use lib/console

kernel repeat do COUNT times : BODY

do 2 times
    say "hi"
```

Output: `hi`, then `hi`. Every `kernel repeat`, `kernel each` and `kernel while` word sets
`WORD["blocks"]`.

**`WORD["literal"]`.** In a pattern, a word in capitals is a place and any other word is part of the
phrase. A word listed here is part of the phrase, as it is written. The flag example above uses it
for `KM`.

**`WORD["inside"]`.** When a line can be grouped two ways, a word with this fact is read inside
the longer phrase that has one of the listed words:

```
use lib/languages/def
use lib/flags
use lib/console
use lib/math

def COUNT boxes REST
    COUNT * 10 + REST

def[inside boxes] COUNT pairs
    COUNT * 2

say 2 boxes 3 pairs
```

Output: `26`, which is `2 boxes (3 pairs)`. Without `[inside boxes]`, the line reads two ways and
the compiler asks which.

### A statement line's facts: `LINE["FACT"]`

| FACT | VALUE | Means |
|---|---|---|
| `"shared c"` | `true` | the lines under it are C that the words of the program share |
| `"hook c"` | `true` | the lines under it are C that the hooks of this file share |
| any other | any | the line stays in its place, with this fact, for the language that reads the program's lines |

The last row is how a language adds statements of its own. The kernel keeps the line and its facts;
the language's reader decides what they mean. A library may only hold such a line in a word.

## The six forms

Six things cannot be ordinary words, because part of the line waits, a variable is set, or a word
ends. The kernel writes their C itself. A library gives them their phrases with the `kernel`
languages, like this:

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
The library's `template` language does this:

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

**2. Bring a reader, in C.** This is how def-lang itself is made:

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

Useful functions:

| Function | Does |
|---|---|
| `line_of(self->line, "text")` | makes a line, at the same place as another |
| `tokens_of(self->line, text)` | splits a text into words, numbers, texts and signs |
| `push(&list, item)` | adds to the end of a `List` |
| `take(size)` | gives memory, filled with zeros |
| `copy(text, length)` | copies part of a text |
| `form("%s!", text)` | makes a text, like `printf` |
| `add(&text, "%s", more)` | adds to a growing `Text` |
| `fail(self->line, "message")` | stops with an error at the line |
| `node_numbered()` | the number for a node a reader makes |

Rules:

- Never free memory in a hook.
- Hooks are compiled once and kept in `~/.cache/deflang`.
- C that a file's hooks share goes under a statement that sets `LINE["hook c"]`, above the
  entries. It can `#include "FILE"` from the file's folder.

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
| `self["words"]` | every word, by its phrase, with its facts |
| `self["languages"]`, `["modifiers"]`, `["statements"]`, `["flags"]` | the entries, by name |
| `self["last word"]` | the word made before this one |
| `self["definition"]` | the word being made (`WORD` in a hook) |
| any other key | your own values |

## Reserved

- `use`, and `language`, `modifier`, `statement`, `flag`, `mistake` at the start of a line
- under an entry: `words`, `hook ...`, `write`, `because`
- under a C word: `given`, `gives`, `answers`
- `"c"` and `"nothing"` as values of `WORD["reads"]`
- `kernel` as a package name, and `A0` to `A7` as place names
- `( ) [ ] ,` are never part of a phrase; `:` only in a loop

`def`, `machine`, `is` and `say` are not reserved. Neither is def-lang.

## Changing the kernel

Change the kernel only for a new form, like the six, that no hook can make.

1. `src/deflang.h`: add the form to `Does` and a node to `What`.
2. `src/words.c`: its name in `DOES[]`, and its places in `takes_right`.
3. `src/kinds.c` and `src/emit.c`: its kinds and its C.
4. A library: a `language kernel NAME` for it and a phrase, and the reader of each language must
   know how to read it.
5. Tests for it, then `make check`, with gcc and with clang.
6. The C of every other test must not change. Time a few programs before and after.
