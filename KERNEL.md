# The kernel

The kernel is the part of def-phrase that every language shares. It has four words of its own, and it turns a tree
of calls into C. Everything else, including the language `def` itself, comes from libraries.

`tests/pages.py` runs every example on this page, so the outputs shown are real.
The examples use a library called `lib` for everyday words such as `say`, `+` and `def`.

The kernel itself knows lines, and what is indented under a line. The sentences of a program, with a `.` at their end, are of
the language `def`, whose [`hook page`](#a-new-language) makes lines of them.

| Part | Read it to |
|---|---|
| [Add to the language](#add-to-the-language), [What stays as it is](#what-stays-as-it-is) | find how a library adds what you need, without the compiler |
| [The four words](#the-four-words), [Resources](#resources), [Comments](#comments) | know what every file shares |
| [The parts of a word](#the-parts-of-a-word) | know what goes under a word: flags, needs, its body, its proofs |
| [Entries, one example each](#entries-one-example-each) | add a language, a statement or a mistake |
| [What goes under an entry](#what-goes-under-an-entry), [Facts](#facts) | look up a hook or a fact |
| [A hook that writes lines](#a-hook-that-writes-lines) | make one line or word out of others |
| [The C of a word that holds lines](#the-c-of-a-word-that-holds-lines) | write a loop or a choice of your own |
| [A new language](#a-new-language), [Hooks in C](#hooks-in-c) | make a language with its own reader |
| [Changing the kernel](#changing-the-kernel) | change the compiler itself |

## Add to the language

What the language can do is said in libraries. A new behavior is a new entry in a library's file, and the compiler stays as it is:

| To add | Write | See |
|---|---|---|
| a word | a `def`, or a `machine` in C | the library's [MODELS.md](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/grammar/def/MODELS.md) |
| something to say of a word (a flag) | a `statement` with `hook define` | [flag](#flag) |
| a line that stands for other lines | a `statement` whose hook adds to `LINE["instead"]` | [A hook that writes lines](#a-hook-that-writes-lines) |
| a flag that makes other words of its word | a `statement` whose hook adds to `WORD["instead"]` | [the same](#a-hook-that-writes-lines) |
| a loop, a choice, a way to end a word | a `machine` with flags | [The C of a word that holds lines](#the-c-of-a-word-that-holds-lines) |
| a title in a word's body | a `statement` that sets `LINE["title of"]` | [`LINE["title of"]`](#linetitle-of) |
| a line that is often written wrong | a `mistake` | [mistake](#mistake) |
| a way to write a body | a `language` | [A new language](#a-new-language) |
| a command, `def-phrase COMMAND` | a `language` with `hook command NAME from FILE`, told in def-phrase | [`hook command`](#a-command) |
| a library of C, like `sqlite3` | a `statement` that sets `LINE["links with"]` | [`LINE["links with"]`](#linelinks-with) |
| a fact of your own | any name the kernel does not have | [Any other `WORD["FACT"]`](#any-other-wordfact) |

1. **Write a hook with facts first.** `WORD["has its name"] is "NAME"` is done by the kernel itself, with
   nothing run or compiled.
2. **Use def-phrase for more**, when a hook must decide something. It runs while compiling.
3. **Use C only when you must**, for example to write a reader.
4. **Never make the app slower.** Hooks cost compile time, never app time.
5. **Give every entry a comment and a test.**

The test program `tests/programs/grows.def` does several of these from one small library.

## What stays as it is

A library written for one version of def-phrase is read by every later one with the same first number (`v1.0.0`, `v1.4.2`):

- the four words, what goes under an entry, and the hooks
- every fact on this page, and what it does
- the kinds a word in C takes and gives, and what its C may write (`GIVE`, `END`, …)
- the table `self`
- in C: the fields and functions under [Hooks in C](#hooks-in-c), and what [runtime/dl.h](runtime/dl.h) says of values

A fact, a hook or a kind may be added. The rest of [src/def-phrase.h](src/def-phrase.h), which a reader in C uses, may change with
any version. A library says the oldest def-phrase it is for in its package.txt, `needs def-phrase v0.59.0`, and an older one then says
that it is too old. Before `v1.0.0`, the second number is the one that counts.

## The four words

| Word | Declares |
|---|---|
| `resources` | the files whose words and entries this file can use, one on a line, under it (see [Resources](#resources)) |
| `language` | a way to start a word, like `def` or `machine` |
| `statement` | a line with a meaning of its own, which is not a call of a word. It says something of its line, like `prefer lib/math`, or of the word it is in, like `ITEM is changed`: that one is called a [flag](#flag) |
| `mistake` | a line that is often written wrong, and the message for it |

The last three declare **entries**. What an entry does is said by its **hooks**, and most hooks only
set **facts**: `WORD["FACT"] is VALUE`.

The kernel declares none itself: `def` and `machine` are languages of the library, and `shared`, `prefer` and
`Proofs:` its statements.

## Resources

A file ends with its resources: a line `resources`, and under it what the file uses, a name on each line.

```
resources
    lib/math
    server
    lib/kernel as self
    total from counter
    total as visits from counter
```

| Line | Brings in |
|---|---|
| `lib/math` | the chapter `math` of the book the app calls `lib` (`lib from ADDRESS` in its package.txt): every file in it, and in its [parts](PACKAGES.md#the-shape-of-an-app) |
| `server` | the chapter `server`, a folder at the top of the app, or the file `server.def` or folder `server` beside this file, or above it in its chapter |
| `lib/kernel as self` | the kernel, under the name `self` |
| `total from counter` | the name `total` that `counter` shares; `total as visits from counter` calls it `visits` here |

They are read before the other lines, so the section can stand at the end of the page, where it is out
of the way of what the page says.

## Comments

A comment is plain lines with a line of `---` under them, or `===` under what the file is, at its
top. Three marks are enough; more are up to the writer. The lines of a comment are the ones just
above that line, back to an empty line or a line less indented than it.

```
Prices in a shop, and what they come to.
========================================

What a price comes to, with the tax.
------------------------------------
```

The kernel leaves comments out of the lines it gives a language, so no language reads them. A
tool's C gets the comment over a line with `comment_over(path, number)`, and whether one is
indented under a line with `comment_under(path, number)`. There is no comment at the end of a line:
`//` there, or `//` or `# ` at the start of a line, is an error that says how to write it.

A word with only a comment under it has its body still to write, as the comment says. Building the
program says so; a language's own command reads the program without that word, so that a tool can
work on its body.

## The parts of a word

A word has up to three parts, in this order, whichever language reads its body:

| Part | Where | What |
|---|---|---|
| what is said of it | right under its line, further in than the body | a line for each thing: a [flag](#flag), or a question that whoever uses the word shows first, a need (`word->flags`, `word->needs`) |
| its body | under that | the lines its language reads |
| its proofs | last, under a title | what always holds once the word ends, a question on each line (`word->proofs`) |

```
def AMOUNT pounds REST
        REST is 0 when left out.
        REST is less than 100.
    AMOUNT * 100 + REST.

Say 2 pounds.

resources
    lib/grammar
    lib/console
    lib/math
    lib/comparison
```

Output: `200`

A line over the body is a flag when a statement the file sees is written so, and else a need. One that is a flag and could ask a
question too is an error, so neither is chosen for you.

The title is a [statement](#statement) of one word and a colon, which `lib/grammar` declares as `Proofs:`. A library can
declare its own, whose fact `title of` is `"proofs"`:

```
statement Always:
    hook line LINE
        LINE["title of"] is "proofs".

def half AMOUNT
        AMOUNT is at least 0.
    AMOUNT / 2.
    Always:
    The result is at least 0.

Say half 6.

resources
    lib/grammar
    lib/console
    lib/math
    lib/comparison
```

Output: `3`

### A word inside a word

A word may be written in the body of another, where a line of it is, in any language the file sees:

```
def invite NAME to EVENT
    template the letter
        Dear NAME,
          come to EVENT!
    Say the letter.

Invite "Ada" to "the party".

resources
    lib/grammar
    lib/console
```

Output:

```
Dear Ada,
  come to the party!
```

- Only the word around it, and the others in it, can say it. Two words may each have their own `the letter`.
- It has the places of the word around it (`NAME`), without their being in its phrase. A place of its own with the same name goes first.
- A body in C is the exception: the kinds of its places are written there, so it has only those of its phrase.
- A place that is not worked out before the word runs, such as the lines under a loop, is not for a word inside.

The kernel makes them words of the file while compiling (`word->within`), and gives each only the places it uses (`word->around`).

### Needs and proofs

A need or a proof is read as a line of the body is, and may use any phrase. `the result` (a word with
[`WORD["is the result"]`](#wordis-the-result)) is what the word gives. Of a word in C that holds
lines, a line holds in those lines. `QUESTION when it ends` ([`WORD["is the end"]`](#wordis-the-end)) holds after a word, of what its
places are then.

The compiler shows each line from what is known before it, with no fixed list of phrases:

- A proof is shown of every way the body can end, of a word that does end. A need is shown where the word is used.
- A phrase in it is known by its own lines, once they are proven: a proof is a chain of proven phrases. The body of
  the word being proven is opened too, when it is one line.
- What is known: the word's needs, the questions and rules before the line, what a loop goes through or
  ended with, and the names set.
- What kind a value is, is known where it is written (`"a"` is a text) and of a word in C, by the kinds it says it gives: a question with an
  [`answers`](#language) line of kinds is answered by it. One answer gives others: what is `int or float` is no `text`, and what is `int`
  is `int or float`.
- Only what the words of the question and of what is known say is used, and what the words in those lines say.
- The compiler does not read C, so the lines of a word in C are taken as true, and `def-phrase proofs` says so of each. `tests/trusted.py` asks each of the library's of
  odd values.

A need that is not shown is asked as the program runs, before the word: an answer other than yes is an error at the line that
used it. `def-phrase proofs` shows it all, `def-phrase build` refuses while something of the app is not shown, and
`def-phrase run` says how many are left.

## Entries, one example each

### language

A language says who reads a word's body. `recipe` is read like `def`, because its hook sets the
FACT `"reads"` to `"def"`:

```
language recipe
    hook define WORD
        WORD["reads"] is "def".

recipe double NUMBER
    NUMBER * 2.

Say double 21.

resources
    lib/grammar
    lib/console
    lib/math
```

Output: `42`

`machine` reads its body itself, and sets [`WORD["in c"]`](#wordin-c), as what it finds there is C. How such a body is written, with
`given`, `gives`, `kept` and `answers`, is the library's: the kernel is told only the kinds, and where the C is. Another language can
have [a way of its own](#a-new-language).

```
machine square NUMBER
    given int gives int
        return NUMBER * NUMBER;

Say square 7.

resources
    lib/grammar
    lib/console
```

Output: `49`

C borrows what it is given: to keep a value, it calls `dl_keep`. With `kept` after a kind, the C
takes the value over instead, and the caller gives it one of its own. A list or table a name holds
is copied when something keeps it, so each holds its own; but where the name is read for the last
time, the C gets the name's own value, uncopied, and the name is unset. A read is the last when no
line after it can read the name before a line sets it again with `is`, counting that the lines
under a word may run again. A word's places, names shared with other words, and a name that a
word's C reads after its lines, like the item of `for each`, are always copied.

```
machine put ITEM last in LIST
    given value kept, list
        dl_list_add(LIST, dl_kept(ITEM));

All is [].
Row is [1, 2].
Put row last in all.
Say all.

resources
    lib/grammar
    lib/forms
    lib/console
```

Output: `[[1, 2]]`. `row` is read for the last time, so `all` holds it without a copy.

A `given` line names the kinds `value`, `int`, `float`, `bool`, `text`, `list` and `table`, and two
that are made as they are gone through: `range`, whole numbers from one to another, and `stream`,
texts made one at a time. A stream's `next` gives the next text, its `rest` all those left as a
list, and its `done` lets go of what it holds; the word that makes it says what they are (see
`dl_stream` in [runtime/dl.h](runtime/dl.h)). A place given `range` or `stream` takes one as it is, and
anywhere else it is a list. A version that gives one is written out where it is used, so a loop
that takes `next` from it at once calls that function itself.

An `answers` line under the `Proofs:` of a word in C, as `Answers int or float.`, lets the compiler work the word out, in place of its C:

| `answers` | The word gives |
|---|---|
| `and`, `or`, `not` | the questions it is given, joined or turned |
| `int or float`, or other kinds | whether its place is one of these kinds |
| `+`, `-`, `*`, `/`, `%` | what C's sign makes of its two numbers |
| `<`, `<=`, `>`, `>=` | what C's sign says of its two numbers |

A wrong one makes the word wrong, so it is an error when the C `gives` another kind, or when another line of the word says the opposite.
`tests/trusted.py` compares the rest with what the C gives.

A text is whole, with its letters after it; a part of another text, which it holds (its `owner`);
or a text that grows, with no owner and its letters apart from it, in room for `dl_room_of` of its
length (see [runtime/dl.h](runtime/dl.h)). A C word may add to the end of a text that grows where
it is when nothing else has it, that is when its count is 1, and then it forgets its hash. When the
text is let go of, its letters are too.

```
shared c
    static bool dl_byte_next(dl_stream s, dl_value *item) {
        if (s->at == s->whole->length) return false;
        *item = dl_of_text(dl_text_part(s->whole, s->at++, 1));
        return true;
    }
    static dl_list dl_byte_rest(dl_stream s) {
        dl_list all = dl_list_new();
        for (dl_value byte; dl_byte_next(s, &byte);) dl_list_add(all, byte);
        return all;
    }

machine each byte of TEXT
    given text kept, gives stream
        return dl_stream_new(TEXT, dl_byte_next, dl_byte_rest, NULL);

machine how many come in STREAM
    given stream, gives int
        int64_t n = 0;
        for (dl_value one; STREAM.as.stream->next(STREAM.as.stream, &one); n++) dl_drop(one);
        return n;

Say how many come in each byte of "abc".
Say each byte of "abc".

resources
    lib/grammar
    lib/console
```

Output: `3`, then `["a", "b", "c"]`: `say` is given a list.

A list holds items of any kinds, and it can change. Its kinds of item are worked out with it, as
a name's kinds are, and grow at each use that puts a value in it: `[1, 2]` is a list of `int`,
`add "x" to it` makes it a list of `int` and `text`. A C word puts in a list it is given only the
values it keeps, the places marked `kept`, and `for each` only an item its lines set; a def puts
in a list what the words in it put in its place. What a word gives back can be what it was given,
so a value put in that is put in those too. A name set to a list holds a copy of its own.

A version given `list of int`, `list of float`, `list of text` or `list of bool` reads the items as
that kind, and is chosen for a list whose items can only be of that kind. Versions are tried in
order, so it comes before the one given `list`. Such a list keeps them bare, as C numbers and
truths, except a list of texts, whose items may be pieces of one text: read them with
`dl_list_get`. A def given a list whose items can be of more than one kind is made once more for
each of those kinds, and the call picks the one that fits as the program runs; a list of mixed
kinds, or of no items, gets the def made for the rest.

```
machine first item of LIST
    given list of int, gives int
        return LIST->items.same[0].i;
    given list, gives value
        return dl_list_get(LIST, 0);

def first of NUMBERS
    First item of NUMBERS.

Say first of [7, 8].
Say first of ["a", 1].

resources
    lib/grammar
    lib/console
```

Output: `7`, then `a`. The first call is to a `first of` made for a list of whole numbers: it has a
whole number to give, with no check of its kind.

### statement

A statement is a line that is not a call of a word. It says something of its line, with `hook line`, or of the
word it is in, with `hook define`; never both. One that [writes other lines](#a-hook-that-writes-lines) may be in a word's body too.

Its `hook line` runs when such a line is read. Here the lines under `helpers` become C that the file's C words share, because the hook sets
`LINE["shared c"]`:

```
statement helpers
    hook line LINE
        LINE["shared c"] is true.

helpers
    static long cube(long n) { return n * n * n; }

machine cube of NUMBER
    given int gives int
        return cube(NUMBER);

Say cube of 3.

resources
    lib/grammar
    lib/console
```

Output: `27`

#### flag

A flag is a statement about a word, with `hook define`. It goes right under the word's line, further in than the body. Here `keep` adds to `WORD["literal"]`, so `KM`
is part of the phrase, not a place:

```
statement keep NAMES
    hook define WORD
        Add "NAMES" to WORD["literal"].

def AMOUNT KM in meters
        Keep KM.
    AMOUNT * 1000.

Say 5 KM in meters.

resources
    lib/grammar
    lib/console
    lib/math
```

Output: `5000`

### mistake

A mistake teaches the compiler a line that people often write wrong. It has no hook. It says how
the wrong line looks (its name, or `words`), what it should be (`write`), and why (`because`).
When a line looks like that and no word reads it, the compiler stops with the reason and the
line as it should be, with the places filled in:

```
mistake echo WORDS
    write say WORDS
    because def-phrase shows a value with `say`

Echo 5.

resources
    lib/grammar
    lib/console
```

The compiler stops with:

```
shop.def, line 5: def-phrase shows a value with `say`: `say 5`
    echo 5
    ^^^^
```

When the line as it should be does not read either, the compiler does not say the mistake, as the
line is then likely something else. A `write` with none of the places is an example of how such a
line is written, not this line: it is said, with `as in` before it, when no other mistake is.

## What goes under an entry

An entry's name is how it is written: `statement helpers` is written `helpers`, and
`mistake echo WORDS` is written `echo` and then anything. The lines under it are these:

| Line | In | Means |
|---|---|---|
| `words PATTERN` | statement, mistake | how it is written, when that is not its name: `statement twice` with `words twice WORDS`, below. A mistake may have several, one for each way |
| `write LINE` | mistake | the line as it should be, with the same places |
| `because TEXT` | mistake | why, said in the error |
| `hook ...` | language, statement | what it does, below |

### Hooks

| Hook | In | Runs when | Written in |
|---|---|---|---|
| `hook define WORD` | language, or a statement about a word | a word is made | facts, or def-phrase |
| `hook define` | the same | a word is made | C |
| `hook body WORD` | language | a word's body is known | def-phrase, which writes the body |
| `hook body` | language | a word's body is known | C |
| `hook line LINE` | a statement about its line | its line is read | facts, or def-phrase |
| `hook line` | the same | its line is read | C |
| `hook page` | language | a file that uses the language is loaded, before any of its lines is read | C |
| `hook read` | language | a word's body is read into a tree | C |
| `hook lines` | language | a program's own lines are read into a tree | C |
| `hook done` | language | a tree is made, to check or change it | C |
| `hook command NAME WORDS from FILE` | language | `def-phrase NAME` is asked for | def-phrase, with the words of FILE |
| `hook command` | language | `def-phrase COMMAND` is one the kernel does not know | C |

With a NAME in capitals (`WORD`, `LINE`), the hook is written in def-phrase and NAME is the table
of the word or the line. Without one, it is C. An entry may have both for one moment: facts in def-phrase, which tell a reader or
an editor what is said, and the C that does it. When a word is made, the hooks run in order: the
language's, then the flags', in the order they are written.

### A hook that writes lines

A statement can stand for other lines: its hook adds them to `LINE["instead"]`, and they are read in the place of its own, wherever it
is, in a word's body too.

```
statement twice WORDS
    hook line LINE
        Add "WORDS" to LINE["instead"].
        Add "WORDS" to LINE["instead"].

def greet NAME
    Twice say "hello " NAME.

Twice say 5.
Greet "Ada".

resources
    lib/grammar
    lib/console
    lib/joined
```

Output: `5`, `5`, `hello Ada`, then `hello Ada`

In a flag, `WORD["instead"]` are lines to read in the place of the whole word. This one gives a word a second phrase:

```
statement also said OTHER
    hook define WORD
        Add "def {phrase}" to WORD["instead"], where phrase is WORD["phrase"].
        Add "def OTHER" to WORD["instead"].
        For each line in WORD["text"] split exactly by a line break:
            Add "    {line}" to WORD["instead"].

def double NUMBER
        Also said NUMBER doubled.
    NUMBER * 2.

Say double 4.
Say 5 doubled.

resources
    lib/grammar
    lib/kernel
    lib/console
    lib/lists
    lib/joined
    lib/forms
    lib/tables
    lib/text
    lib/math
```

Output: `8`, then `10`

| The hook has | Which is |
|---|---|
| `WORD["phrase"]` | the word's phrase, as written |
| `WORD["text"]`, `LINE["text"]` | what is under the word or the line, as text; without this flag |
| `WORD["took"]["NAME"]` | what the place NAME of the entry took; `"NAME"` in a text of the hook is that too |

- What it writes is lines, not sentences: one thing on each, indented as in a file, with no `.` at the end.
- They see the file's words, and those of the hook's file.
- A hook of only such lines runs nothing. One that does more needs the resource `kernel` in its file.

## Facts

A fact line is one of:

```
WORD["FACT"] is VALUE.
Add VALUE to WORD["FACT"].
LINE["FACT"] is VALUE.
```

FACT is one of the names below, or [one of your own](#any-other-wordfact). VALUE is a number, a text, `true`, `false`, or a place of
the entry, like `NAMES`. A hook of only fact lines is done by the kernel, with nothing compiled.

### A word's facts

These are set in a `hook define WORD` of a language or a flag.

| Fact | VALUE | Says |
|---|---|---|
| [`WORD["reads"]`](#wordreads) | a language's name, or `"nothing"` | who reads the word's body |
| [`WORD["in c"]`](#wordin-c) | `true` or `false` | what that language finds in the body is C |
| [`WORD["indented"]`](#wordindented) | place names, added | places that take the lines indented under the line |
| [`WORD["later"]`](#wordlater) | place names, added | places worked out where the word's C uses them |
| [`WORD["decides"]`](#worddecides) | a place name | the question that picks which later place runs |
| [`WORD["ends"]`](#wordends) | `true` or `false` | the word may end the word it is in |
| [`WORD["own"]`](#wordown) | `true` or `false` | only the files of the word's own package see it |
| [`WORD["stops"]`](#wordstops) | `true` or `false` | the word never comes back |
| [`WORD["outside"]`](#wordoutside) | `true` or `false` | the word reaches outside the program: what it said while compiling is not kept |
| [`WORD["is the result"]`](#wordis-the-result) | `true` or `false` | the word is what a def gives, for its proofs |
| [`WORD["is the end"]`](#wordis-the-end) | `true` or `false` | the word is when a word ends, for its proofs |
| [`WORD["has its name"]`](#wordhas-its-name) | a place name, or `""` | the place is a variable's name, which gets what the word gives |
| [`WORD["is changed"]`](#wordis-changed) | place names, added | places of a def that are the names given there, which its lines set; of a word in C, the lists and tables it changes |
| [`WORD["literal"]`](#wordliteral) | words, added | words in capitals that are part of the phrase |
| [`WORD["signs"]`](#wordsigns) | a sign and a name, added | a sign beside a place, like the `ⁿ` of `NUMBERⁿ`, is a place of that name |
| [`WORD["is its name"]`](#wordis-its-name) | place names, added | the value of the place is the name written there, as a text |
| [`WORD["c name"]`](#wordc-name) | a C name | what other C calls the word by |
| [`WORD["lines"]`](#a-new-language) | lines, added | the word's body, in a `hook body WORD` |
| [`WORD["instead"]`](#a-hook-that-writes-lines) | lines, added | what is read in the place of the word |
| [any other](#any-other-wordfact) | any | what a library says of its own |

#### `WORD["reads"]`

Who reads the word's body. VALUE is one of:

- a language's name, like `"def"`: that language's `hook read` reads the body. The file the entry
  is written in must have that language among its resources. See `recipe` under [language](#language).
- `"nothing"`: the word has no body.

#### `WORD["in c"]`

`true` or `false`. With `true`, the `hook read` of the language makes no tree: it finds C in the body, and says with
`version_added` which kinds each piece is for. See [A new language](#a-new-language).

#### `WORD["indented"]`

Names of places, added with `add "NAMES" to WORD["indented"]`. An indented place takes the lines
indented under the line, and the word's C puts them where they run. The library's flag `BODY is under it` sets it:

```
machine do COUNT times BODY
        BODY is under it.
    given int
        for (int64_t again = 0; again < COUNT; again++) BODY

Do 2 times:
    Say "hi".

resources
    lib/grammar
    lib/console
```

Output: `hi`, then `hi`. An indented place is not written in the line: `do 2 times` is the whole line.

With two indented places, the second is in the middle of the phrase. The line ends where the
first one begins, and the rest of the phrase is the line after its lines, at the same indent:

```
machine check QUESTION THEN else ELSE
        THEN is under it.
        ELSE is under it.
        QUESTION decides.
    given bool
        if (QUESTION) THEN else ELSE

Check 2 > 1:
    Say "bigger".
Else:
    Say "not bigger".

resources
    lib/grammar
    lib/console
    lib/comparison
```

Output: `bigger`. `THEN` is the lines under `check 2 > 1`, and `ELSE` the lines under `else`.

#### `WORD["later"]`

Names of places, added with `add "NAMES" to WORD["later"]`. A place is normally worked out once,
before the word runs. A later place is worked out where the word's C uses it, as often as the C
says. An indented place is always later. The library's flag `QUESTION is worked out later` sets it:

```
machine as long as QUESTION BODY
        BODY is under it.
        QUESTION is worked out later.
    given bool
        while (QUESTION) BODY

x is 1.
As long as x < 100:
    x is x * 3.
Say x.

resources
    lib/grammar
    lib/forms
    lib/console
    lib/comparison
    lib/math
```

Output: `243`. `x < 100` is asked before each time.

The `given` line says what a later place is:

- `bool`: a question. It is written where the C uses it, as true or false.
- `nothing`: a step, a line that gives nothing, like `say "hi"`. It is written where the C uses it,
  followed by `;`.
- any other kind: a value. The C uses it with `GIVE(PLACE)`, below.

A word may have a `given` line with a step in a place and another with a value in the same place. What is written
there picks one: `say "hi"` the step, `"hi"` the value.

#### `WORD["decides"]`

The name of a place, set with `WORD["decides"] is "NAME"`. The word runs only one of its later
places, and this place decides which: the first when it is true, the second when it is false. When
its answer is known while compiling, only that place is written, and the question is not. Every
kind is taken in it: a value that is not `true` or `false` counts as true unless it is nothing,
`false`, 0 or empty. See `check` under [`WORD["indented"]`](#wordindented); the library's flag `QUESTION decides` sets it.

#### `WORD["ends"]`

`true` or `false`. With `true`, the word's C may end the word it is used in, which then gives the
value of a later place. This is how a word gives its value before its last sentence:

```
machine stop with VALUE
        VALUE is worked out later.
        Ends the word.
    given value
        END(VALUE);

def size of N
    Stop with "none" when N = 0.
    Stop with "one" when N = 1.
    "many".

Say size of 0.
Say size of 1.
Say size of 7.

resources
    lib/grammar
    lib/forms
    lib/console
    lib/comparison
```

Output: `none`, `one`, then `many`. The kinds of `VALUE` are kinds that `size of` gives. Such a word
is used only in a word, and only as a step: a line of its own, or a place given `nothing`, like
`STEP` in `STEP when QUESTION`. The library's flag `ends the word` sets it.

A line that surely ends the word ends its lines there: `stop with N when N is a whole number`, in
the word made for a whole number, where the compiler answers the question from the kinds. The
lines below it are not compiled for that kind, and give it none of their kinds.

#### `WORD["own"]`

`true` or `false`. With `true`, only the files of the package the word is in see it: it is a step
of the package's other words. A file of another package does not see it, even when it uses the
word's file, so a program cannot call it, `find` does not show it, the find index leaves it out,
and a line that names it is told what it would be told of any word that is not there. The words
that use it still run it, as their lines are the package's. The C of a machine word with a C name
is still called by that name.

#### `WORD["stops"]`

`true` or `false`. With `true`, the word never comes back, so what is proven of a line after it holds only where the word was
not come to. The library's flag `never goes on` sets it, for `give up because MESSAGE`.

#### `WORD["outside"]`

`true` or `false`. With `true`, what the word gives or changes is outside the program: a file, the clock, what a
person types. The compiler keeps what lines said while compiling and does not run them again while nothing they
are made of changed. Lines that run such a word run again each time. The library's flag `can differ each time` sets it.

#### `WORD["is the result"]`

`true` or `false`. With `true`, the word is what the def around it gives, for the lines under that def's `Proofs:`. It is said
nowhere else, and its C never runs. The library's flag `is what a def gives` sets it, for `the result`.

#### `WORD["is the end"]`

`true` or `false`. With `true`, the word is the time a word is done, for the lines under that word's `Proofs:`.
`repeat until QUESTION` says `QUESTION when it ends`, and `add ITEM to LIST` says `the count of LIST > 0 when it ends`, so the lines after
them can rest on it. It is said nowhere else. The
library's flag `is when a word ends` sets it, for `it ends`.

#### `WORD["has its name"]`

A place name, or `""` for none. A place is normally given a value. The place named here takes a
variable's name instead, and the variable gets what the word gives, as in `NAME is VALUE`,
and so does a place that is not the first: `put twice VALUE into NAME`. A C word gets the name as a
text, or sets the variable itself with `SET(NAME, VALUE)`, below. The library's flag
`NAME is set` sets it.

#### `WORD["is changed"]`

Names of places of a def, added with `add "NAMES" to WORD["is changed"]`. A def's place is
normally a value it is given, and its lines may not set it. A place named here is the name given
there, as it is, not a copy of its value: the lines read it and set it, and the caller's name has
what they set, of whatever kind. Such a place is given a name, never a value, and a line that
gives it to a word that changes it sets that name too. The library's flag `ITEM is changed`
sets it:

```
def ITEM exceeds STEP
        ITEM is changed.
    ITEM is ITEM + STEP.

x is 5.
x exceeds 3.
Say x.

resources
    lib/grammar
    lib/forms
    lib/console
    lib/math
```

Output: `8`. In the C the def is given where the name is, so a text the name alone has can grow
where it is, in a def that calls itself too, and what else the call is given is held while it
runs.

For a word in C, the places named are the lists and tables its C puts something in or takes something out of, as
`add ITEM to LIST`. Proofs rest on it: a word in C that says none changes none. One that sets a name for its lines, as
`for each ITEM in ITEMS`, changes ITEMS only where those lines set ITEM.

#### `WORD["literal"]`

Words, added with `add "NAMES" to WORD["literal"]`. In a pattern, a word in capitals is a place
and any other word is part of the phrase. A word listed here is part of the phrase, as written. See
`keep` under [flag](#flag): `def AMOUNT KM in meters`, with `keep KM`, is written `5 KM in meters`.

#### `WORD["signs"]`

A sign that is a place, and what the place is called, added with `add "SIGN NAME" to WORD["signs"]`. A sign
is what a phrase writes right beside a place, as `²` in `NUMBER²`; it is part of the phrase, unless it is
added here. The library's flag `ⁿ is N` does that: in `def NUMBERⁿ`, `ⁿ` is the place N. What `ⁿ` says in
a line is for the language that reads it: for `def`, the name `n`, N in small letters.

#### `WORD["is its name"]`

Names of places, added with `add "NAMES" to WORD["is its name"]`. Such a place takes one word, as
it is written in the line, and the word gets it as a text: with `ITEM` added, `ITEM of TABLE` reads
`x of point` with ITEM the text `"x"`. The library's flag `ITEM is taken as written` sets it.

#### `WORD["c name"]`

A name C can have, like `"dl_letters"`, for a word whose body is C. Any C in the program, in
shared C or in another word's body, calls the word by that name, with its places in order
and then `where`: `dl_letters(TEXT, where)`. The call goes to the same function the word itself
runs, so it costs nothing more. A word with one `given` line takes and gives its kinds in C, like
`int64_t`; a word with several takes and gives values, `dl_value`, and picks its version as it does
in a program. The word is a C function, with no indented, later or naming places and no `END`. The
library's flag `c calls it NAME` sets it:

```
machine twice NUMBER
        c calls it twice.
    given int, gives int
        return NUMBER * 2;

machine four times NUMBER
    given int, gives int
        return twice(twice(NUMBER, where), where);

Say four times 5.

resources
    lib/grammar
    lib/console
```

Output: `20`.

#### Any other `WORD["FACT"]`

A library may set facts of its own. They are kept with the word, for whoever asks: C with `fact_in(&word->facts, "FACT")`, and lines that
run while compiling with `self["words"][PHRASE]["FACT"]`. The file that sets a fact reads it too. The language `def` stops at one
that nothing reads, as it would do nothing and not say so.

### A statement line's facts

These are set in a `hook line LINE` of a statement.

| Fact | VALUE | Says |
|---|---|---|
| [`LINE["shared c"]`](#lineshared-c) | `true` | the lines under it are C the program's words share |
| [`LINE["hook c"]`](#linehook-c) | `true` | the lines under it are C this file's hooks share |
| [`LINE["runs first"]`, `LINE["runs last"]`](#lineruns-first-and-lineruns-last) | a name | the lines under it run before, or after, lines that run while compiling |
| [`LINE["title of"]`](#linetitle-of) | `"proofs"`, or a name of your own | the line is a title in a word's body |
| [`LINE["links with"]`](#linelinks-with) | the name of a library of C | the app is linked with it |
| [`LINE["instead"]`](#a-hook-that-writes-lines) | lines, added | what is read in the place of the line |
| [`LINE["is not mine"]`](#lineis-not-mine) | `true` | the line only looks like the statement |
| [any other `LINE["FACT"]`](#any-other-linefact) | anything | for the language that reads the program's lines |

#### `LINE["shared c"]`

`true`: the lines under the line are C that the words of the program share. See `helpers` under
[statement](#statement).

#### `LINE["hook c"]`

`true`: the lines under the line are C that the hooks of this file share, written before them
when they are compiled. Write it above the entries whose hooks use it. It can `#include "FILE"`
from the file's folder.

#### `LINE["title of"]`

The lines under the line, after the body, are kept with the word under this name. `"proofs"` is what always holds of the word, which the
compiler shows (see [The parts of a word](#the-parts-of-a-word)). Any other name is a library's own: its C has the lines with
`titled(word, "notes")`. The statement's name is one word with a capital, and a colon: `statement Notes:`.

#### `LINE["links with"]`

The name of a library of C, as the linker has it: `"sqlite3"` for `-lsqlite3`. Every app that uses the file is linked with it. `m` and
threads are always there.

#### `LINE["is not mine"]`

`true`: the line is written like the statement and means something else, so it is read as if the statement were not there.

```
statement COUNT cups of WHAT
    hook line LINE
        Fits is whether the number "COUNT" holds is not nothing.
        LINE["is not mine"] is not fits.
        Fits? Add "say COUNT * 240" to LINE["instead"].

def my cups of WHAT
    Say WHAT " in my cups".

2 cups of flour.
My cups of "tea".

resources
    lib/grammar
    lib/kernel
    lib/console
    lib/forms
    lib/joined
    lib/kinds
    lib/lists
    lib/logic
    lib/math
    lib/numbers
    lib/tables
```

Output: `480`, then `tea in my cups`

#### `LINE["runs first"]` and `LINE["runs last"]`

A name. When a file that uses this one through the resource `.../kernel` has lines that run while compiling,
the lines under the line run before them, or after them. There, the name is written as that file's
name for the kernel. The kernel knows no words, so this is how a library says, in its own, how
`self` is filled and given back:

```
Before lines run while compiling with SELF:
    SELF is the language as it is.

After lines run while compiling with SELF:
    Tell the compiler SELF.
```

These are the lines of the library's `kernel`, under statements that set the two facts to
`"SELF"`. The kernel leaves the language in the file named by the environment's
`DEF_PHRASE_STATE`, and reads what changed from the one named by `DEF_PHRASE_TOLD`. In both, a
record is a line: how deep, the name, the kind and the value, with a tab between.

#### Any other `LINE["FACT"]`

The kernel does not know it, so it is for the language that reads the program's lines. The line
stays in its place, and the statement's facts are kept with it; that language's reader decides
what they mean. This is how a language adds statements of its own. A library may only hold such a
line in a word.

## The C of a word that holds lines

A C word with an indented place, a later place, `WORD["ends"]`, or a `SET` is not called. Its C is
written where the word is used, with its places filled in. A place that is worked out first is its
value, an indented place is its lines, and a later place is as its `given` line says. In that C:

| Written | Is |
|---|---|
| `GIVE(PLACE)` | the word gives the value of the later place PLACE |
| `GIVE(x)` | the word gives x, any C value of the kind it gives |
| `TRY(PLACE)` | runs the later place PLACE: `1` when it was done, `0` when an error stopped it |
| `ADD(PLACE)` | the value of the later place PLACE goes at the end of the list the word gives |
| `END(PLACE)` | the word it is used in ends, and gives the value of PLACE. Needs `WORD["ends"]` |
| `END()` | the word it is used in ends, and gives what it has so far. Needs `WORD["ends"]` |
| `SET(NAME, VALUE)` | the variable named in place NAME gets VALUE. Needs `WORD["has its name"]` to be NAME |
| `SETS(NAME)` | `1` when the word's indented lines set the variable named in NAME, else `0` |
| `where` | the place in the program, for errors |

With `gives YES or NO` after the kinds of a `given` line, the word gives what those places give.
This word works out only one of two values:

```
machine YES or else NO by QUESTION
        YES is worked out later.
        NO is worked out later.
        QUESTION decides.
    given value, value, bool gives YES or NO
        if (QUESTION) GIVE(YES); else GIVE(NO);

def loud TEXT
    Say "working out " TEXT.
    TEXT.

Say loud "a" or else loud "b" by 2 < 1.

resources
    lib/grammar
    lib/console
    lib/comparison
    lib/joined
```

Output: `working out b`, then `b`. `loud "a"` is never worked out.

`TRY` is how a library lets a program go on after an error. The C below asks about a step:

```
machine STEP it broke
        STEP is worked out later.
    given nothing, gives bool
        GIVE(!TRY(STEP));

Say 1 / 0.
It broke?
    Say "carried on, though " 2 + 2.

resources
    lib/grammar
    lib/console
    lib/math
    lib/joined
```

Output: `carried on, though 4`. (That `it broke?` asks about the line before it is the language
`def`'s doing: see def-phrase-lib's READING.md.)

- An error is what C says with `dl_error(where, "...", ...)`, or with `dl_fail(where, TEXT)`, which
  takes over a `dl_text`. `dl_reason()` gives, as a `dl_text`, what the last one that a `TRY` stopped said.
- What the def-phrase words in between held is let go of. What C holds itself is not: free it
  before `dl_error`.
- What was changed before the error stays changed.
- A name that is not set yet, and memory that runs out, end the program all the same.
- A program with no `TRY` in it is the same C as before: only what runs under one is written a second time,
  with a list of what it holds.

The words a library makes this way are ordinary words, with phrases of its own. A library can name
them in any language, and its reader reads them like any other word.

`ADD` makes a list one value at a time, each worked out where the C says:

```
machine COUNT tries at MADE
        MADE is worked out later.
    given int, value, gives list
        for (int64_t n = 0; n < COUNT; n++) ADD(MADE);

Tries is 3 tries at (6 * 7).
Say tries.

resources
    lib/grammar
    lib/forms
    lib/console
    lib/math
```

Output: `[42, 42, 42]`.

## A new language

There are two ways to add a whole language.

**1. Write its body as def-phrase, while compiling.** A `hook body WORD` in def-phrase gets the body
in `WORD["text"]` and the places in `WORD["places"]`, and adds def-phrase lines to `WORD["lines"]`.
This one makes a word of a list of lines:

```
language list
    hook define WORD
        WORD["reads"] is "def".
    hook body WORD
        Add "all is an empty list" to WORD["lines"].
        For each line in WORD["text"] split exactly by a line break:
            Add "add {line} to all" to WORD["lines"].
        Add "all" to WORD["lines"].

list small primes
    2
    3
    5

Say small primes.

resources
    lib/grammar
    lib/kernel
    lib/console
    lib/lists
    lib/joined
    lib/forms
    lib/text
    lib/tables
```

Output: `[2, 3, 5]`

A `hook body WORD` in def-phrase runs when every word of the file is known, those below it too. When it stops, as with
`give up because`, the error is told at the word's line.

A `hook body` in C may write the body as C instead: it sets `does` to `CCODE` and `reads` to `BODY_VERSIONS`, and adds the versions
as the reader below does. The library's `template` does this.

**2. Bring a reader, in C.** This is how the language `def` is made:

| Hook | def-phrase's |
|---|---|
| `hook page` | lays out a file: makes lines of its sentences |
| `hook read` | reads a word's lines into a tree |
| `hook lines` | reads a program's own lines |
| `hook command` | `def-phrase plan`, `find`, `index` and `read` |
| `hook command check from commands/check` | `def-phrase check` and `describe`, told in def-phrase |

A program's own lines are read by the language with `hook lines` that the program uses.

#### A body in C, written your way

A language whose words are C needs only a `hook read`, and [`WORD["in c"]`](#wordin-c). Here `KIND -> KIND` says what a word of one
place takes and gives:

```
language native
    hook define WORD
        WORD["reads"] is "native".
        WORD["in c"] is true.
    hook read
        for (size_t i = 0; i < self->lines->length; i++) {
            Line *line = self->lines->at[i];
            Tokens said = tokens_of(line, line->text);
            const char *from = kind_named(said.at[0].text), *to = kind_named(said.at[said.length - 1].text);
            if (!from || !to) fail(line, "a line of `native` is `KIND -> KIND`, with its C under it");
            Version *version = version_added(self->word, line);
            version->given[0] = from, version->gives = to;
            push(&version->among, (void *)to);
        }

native triple NUMBER
    int -> int
        return NUMBER * 3;
    float -> float
        return NUMBER * 3;

Say triple 14.
Say triple 0.5.

resources
    lib/grammar
    lib/console
```

Output: `42`, then `1.5`.

When its lines have words of their own, as `given` and `gives`, list them in the comment over the language, each further in and with
two spaces or more before what it means. The editor colors those words, and shows what is said of each:

```text
A word whose body is C.
  given    the kinds the word takes, one for each argument
  gives    the kind the C makes
----------------------------------------------------------
```

What the reader sets, of a `Version` and of the word:

| Field | Is |
|---|---|
| `version->given[0]` ... `[7]` | the kind of each place; `NULL` for one that is lines |
| `version->gives` | the kind it gives; `NULL` for nothing, `"value"` for one of several |
| `version->among` | each kind it may give |
| `version->gives_places` | a bit for each later place whose value it gives |
| `word->keeps` | a bit for each place whose value the C takes over |
| `word->as_c` | the sign of C the word is, of two numbers |
| `word->answers`, `word->asks` | what a question asks: `ASKS_KIND` and the kinds, or `ASKS_AND`, `ASKS_OR`, `ASKS_NOT` of its places |
| `word->answered` | the line that says one of the last two, for an error |

#### A command

A command is told in def-phrase, with the words of a file:

```text
language def
    hook command describe --json LINE from commands/describe
        Describe what is asked of the program as it is.
```

- **After its name is what it is asked**: `--json` may be there or not, and `LINE` must be. The program comes last, as for any command.
- **The file is read only when the command is asked for**, so it makes no program slower. Keep it where nothing else brings it: in a
  folder of the chapter with no file of the folder's name, as `commands` has no `commands/commands.def`.
- **It is an app**, built once and kept until one of its files changes. What it says is what the command says, and it exits as the app does.
- **One that takes `LINE` is told of the word at that line alone**, and of those it says: no other sentence is read. So it takes as long
  in a large program as in a small one, and works while another sentence is wrong. The file then has no `block` or `sentences`, and the word no `uses`.
- **`the program as it is`**, of `lib/kernel`, is the program it was asked about, as a table:

| Of | Key | Holds |
|---|---|---|
| the program | `asked` | what comes after the command's name: `--json` is true or false, `LINE` a text |
| | `start` | the path of the file the app starts in; an empty text for a file that is no app |
| | `files` | the files of the program's own package that it uses, the one asked for first |
| | `glossary` | each word that these define or say, by its number |
| a file | `path`, `name` | where it is, and what errors call it |
| | `vocabulary` | the numbers of the words it defines |
| | `block`, `sentences` | its lines as they are written, and what they say |
| a word | `phrases`, `places`, `holds` | how it is said, the names of its places, and which of those are sentences |
| | `language`, `body` | what it is written in, and what that is: `"sentences"`, `"C"`, or `"made anew"` for each use |
| | `gives`, `sets`, `ends` | the kinds its C gives, the place that is a name it sets, and whether it ends the word it is said in |
| | `line`, `comment` | where it starts, and what is written over it |
| | `place`, `made` | which it is of the words that its line makes, and how many those are |
| one it defines | `headers`, `uses` | the line of each phrase, and how often it is said, by lines that run while compiling too |
| | `origin` | `"written"`, `"inside another"`, or `"made by a line"` |
| | `block`, `sentences` | its lines as they are written, none when its body is C, and what they say |
| a line | `line`, `text`, `block` | where it is, what is written, and the lines under it |
| a sentence | `line`, `text`, `path` | where it is and what is written; `path` only when that is in another package |
| | `asks`, `says`, `sentences` | whether it ends with `?`, what it says, and the sentences under it |
| what it says | | a value or a name is a text, as it is written; a phrase is a table |
| a phrase | `word`, `given`, `under` | the number of its word, what is in its places, and the sentences in those that hold some |
| | `written` | what is written, in turns with the name of the place that comes next: `["", "A", " + ", "B", ""]` |

`hook command` alone is C: it has the words after `def-phrase` in `self->args`, and sets `self->declined` when the command is not its
own. The language that reads the program's lines is asked first, then each other language its file uses. So a language with nothing
but a command is how a library adds one.

`hook page` gets every line of a file in `self->lines`, each with what is indented under it, and changes them in place. It runs once
a file, before any word is known, so it can go only by how the file is written. A line it makes says in `line->pieces` where
each part of it is in the file, so an error points there. `source->sentences` is then `true`. The header of a word it finds inside
another's body has `line->nested` set.

## Hooks in C

A C hook is the body of `void hook(Hook *self)`, written against [src/def-phrase.h](src/def-phrase.h).

| Field | Is |
|---|---|
| `self->word` | the word being made (NULL in a `hook line`) |
| `self->before` | the word made before it |
| `self->phrase` | the phrase as written; a hook may change it |
| `self->line` | the line being read |
| `self->args[0]` ... `[7]` | what the places of `words` took |
| `self->replace` | lines (`Line`) to read in the place of this one |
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
| `rewrite(line, "text")` | before `fail`: the line written another way that fixes the error; `problems --json` lists each as `{"line", "text"}` in `rewrites` |
| `fact_in(&word->facts, "FACT")`, `keep_fact(...)` | a fact a library set, of a word or of a line its C made; and keeps one |
| `version_added(word, line)` | a version of a word in C, whose C is the lines under `line` |
| `kind_named("int")` | the kind of that name, or `NULL` |
| `titled(word, "notes")` | the lines under that title in the word's body, or `NULL` |
| `phrase_text(word, 0)` | the word's phrase, as written |
| `node_numbered()` | the number for a node a reader makes |

A C hook that needs to know whether something works, such as whether a line reads another way, can
try it: `tried(work, given)` runs `work(given)` and gives the text it gives, or `NULL` when an error
stops it. The error is not said, and nothing the work did to what the compiler keeps is left: what it
takes and pushes is let go of. Before it changes anything else that was there, it says so with
`changes(&it, sizeof it)`, or with `remember(&it, sizeof it)` for a variable of its own, so that it is put
back too.

Rules:

- Never free memory in a hook.
- Hooks are compiled once and kept in `~/.cache/def-phrase`.
- C that a file's hooks share goes under a statement that sets `LINE["hook c"]`, above the
  entries. It can `#include "FILE"` from the file's folder.

This statement reads its own line twice:

```
statement twice
    words twice WORDS
    hook line
        push(&self->replace, line_of(self->line, self->args[0]));
        push(&self->replace, line_of(self->line, self->args[0]));

Twice say 5.

resources
    lib/grammar
    lib/console
```

Output: `5`, then `5`.

## The language while compiling

A file with the resource `lib/kernel as self` can read the language as a table while compiling:

| Key | Holds |
|---|---|
| `self["words"]` | every word, by its phrase, with its facts, the `language` it is written in, whether this file sees it (`is seen`), and whether it is this file's own (`is here`) |
| `self["languages"]`, `["statements"]`, `["flags"]` | the entries, by name; `flags` are the statements about a word |
| `self["last word"]` | the word made before this one |
| `self["definition"]` | the word being made (`WORD` in a hook) |
| any other key | your own values |

## Reserved

- `resources`, and `language`, `statement`, `mistake` at the start of a line
- under an entry: `words`, `hook ...`, `write`, `because`
- `"nothing"` as a value of `WORD["reads"]`
- `kernel` as a package name, and `A0` to `A7` as place names
- `( ) [ ] ,` are never part of a phrase
- what a phrase writes right beside a place, and is no letter of English, is a *sign*, a word of its own:
  `def NUMBER²` has the place `NUMBER` and the sign `²`, and `def √NUMBER` the sign `√`. The lines of a file
  that sees the word take the sign apart too, so `x²` is `x` and `²` there. A name is still any name:
  where a file sets `x²`, `φβ` or `√` (`x² is 3`), that is one word in all the lines of the file. What it
  means where a phrase reads it too is for the language to say.
  The kernel knows no sign by itself
- the subscripts `₀` to `₉` belong to the word they are in, so `X₂` is a
  name in capitals, a place
- in the C of a word, a place's name that C does not take is rewritten, where the C says it outside
  texts: letters, digits and `_` stay, a digit first has `_` before it, and any other character is
  `_U` and its number, so `X₂` is `X_U2082` and `1Δβ` would be `_1_U0394_U03B2`. When another place, or the
  C itself, has that name already, the compiler says so
- a line of three or more `=` or of three or more `-`, and nothing else, ends a comment; `//` outside a text, and `#`
  with a space or `#` after it at the start of a line, are errors; so none of them is part of a phrase
- in the C of a word that holds lines: `GIVE`, `ADD`, `TRY`, `END`, `SET`, `SETS` and `where`

`def`, `machine`, `is` and `say` are not reserved. Neither is the language `def`.

## Changing the kernel

Change the kernel only for something no fact, flag or hook can make: see [Add to the language](#add-to-the-language) first. If it is a gap, close the
gap, so that the next behavior like it is a library's.

1. `src/def-phrase.h`: the fields it needs, in `Word` or `Node`.
2. `src/words.c`: its fact, a row in `word_facts`, or in `set_fact` when it sets more than one field.
3. `src/kinds.c`, `src/proofs.c` and `src/emit.c`: its kinds, what is known of it, and its C. `src/follows.c` shows what follows from what is known.
4. Tests for it, then `make check`, with gcc and with clang.
5. The C of every other test must not change, but where the change is meant to change it. Time a
   few programs before and after.
