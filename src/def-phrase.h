/* The def-phrase compiler: reads a program and its libraries, and writes C.
 * Everything it allocates lives until it exits, so nothing is ever freed twice
 * or used after being freed. */
#ifndef DEF_PHRASE_H
#define DEF_PHRASE_H
#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
/* `setjmp`, for where `longjmp` goes straight back. On Windows that one walks through each function on the way, and is lost in one
 * that ends with a call that never comes back: with no frame it does not. runtime/dl.c has the same */
#if defined(_WIN32) && defined(__x86_64__)
#define mark_back(back) _setjmp(back, NULL)
#else
#define mark_back(back) setjmp(back)
#endif

/* system/memory.c */
void *take(size_t size); /* zeroed */
typedef struct { void **at; size_t length, room; } List;
void push(List *list, void *item);
/* `each(Line, line, &lines) ...`: the lines after it for each item of a list, which may not grow while they run */
#define each(Type, one, list) for (Type **one##_at = (Type **)(list)->at, *one; one##_at < (Type **)(list)->at + (list)->length && (one = *one##_at, true); one##_at++)
typedef struct { char *at; size_t length, room; } Text;
void add(Text *text, const char *format, ...) __attribute__((format(printf, 2, 3)));
char *copy(const char *from, size_t length);
char *form(const char *format, ...) __attribute__((format(printf, 1, 2)));
bool same_text(const char *a, const char *b);
/* What WORK gives, a text, or NULL when it gives none or an error stops it: the error is not said.
 * Nothing it did is left: all the compiler keeps is as it was. What WORK is about to change of what was
 * there before it, it says first, with `changes`; `push` does so itself. A variable outside `take` that
 * reading lines can change is one to `remember` before, so that it is put back too. */
const char *tried(const char *(*work)(void *), void *given);
void changes(const void *at, size_t size);
void remember(void *at, size_t size);
bool trying(void);             /* something is being tried: an error only ends that */
_Noreturn void give_up(void);  /* ends it */

/* source/ */
typedef struct Line Line;
struct Line {
    const char *file, *text; /* the text without its indentation */
    int number, indent;
    List below; /* of Line: the lines indented under it */
    struct Source *source; /* the file it is in */
    bool sees_all;         /* a line of the compiler's own: every word reads it */
    struct Source *also;   /* a line a hook wrote may use the entries of the hook's file too */
    struct Source *words_of; /* a line a language's `hook body` wrote sees the words of the language's file too */
    const char *taken_apart; /* a name, for a line that is one, read as its letters and signs: `x²` as `x` and `²` */
    size_t about;          /* how many of `below` come first, further in than the rest: what is said of the word (see parts_of) */
    List pieces;           /* of Piece: where a sentence is in the file, when it is not a line of its own as it stands */
    const struct Line *told; /* the sentence as the file has it, when its language reads it written another way: errors show this one */
    struct Wrong *wrong;   /* what is wrong with it, for whoever reads it to say; the rest of the file reads without it */
    bool nested;           /* the header of a word written in the body of another, as the language that reads the body found it */
    struct Word *within;   /* the word whose body it is in, for one that has words of its own */
    List facts;            /* of FactKept: what a hook that made the line says of it, for whoever reads it */
};
typedef struct Wrong { const Line *line; const char *said, *help; } Wrong;
/* What of a sentence is in one line of the file: its letters from FROM on are those of OF, the line's text, from AT on. */
typedef struct { int from, at, number; const char *of; } Piece;
/* The lines under `line`, for the start or the end of what runs while compiling, in files that use
 * the file they are in; `name` is what they call the kernel. */
typedef struct { const Line *line; const char *name; } Wrap;
/* A file, and its resources, the files it uses: its lines are read with its own words and theirs, not with
 * what those use in turn. */
typedef struct Source {
    const char *path;
    List uses;         /* of Source */
    const char *kernel; /* what its lines call the kernel, by its resource `kernel`, or NULL */
    const char *wrote; /* what its own lines put in the kernel's tables, as records */
    List takes;        /* of Take: the shared names it took, `NAME from FILE` */
    List changes;      /* of Change: what its own lines changed about words */
    List hook_c;       /* of Line: C its hooks share, the lines under each (`hook c`) */
    List runs_first, runs_last; /* of Wrap: lines around those that run while compiling (`runs first`, `runs last`) */
    const Line *using; /* while its resources are read: the line being read; a file that uses it back sees none of its words yet */
    bool read;         /* all its lines are read */
    unsigned long long hash; /* of its text, once asked */
    bool sentences; /* it is told in sentences: a value that a later sentence of the same block takes the place of is an error */
    const struct Package *package; /* the package it is in, once asked */
} Source;
typedef enum { WORD, NUMBER, STRING, MARK, SIGN } Kind; /* SIGN: what a def writes right beside a place: `²`, `√` */
typedef struct { Kind kind; const char *text; int at, length; } Token; /* at: where it starts in the line */
typedef struct { Token *at; int length; } Tokens;
_Noreturn void fail(const Line *line, const char *format, ...) __attribute__((format(printf, 2, 3)));
const char *noted(void); /* what `note` set, or NULL */
void note(const char *text); /* what `fail` says after the line, once: help for fixing it */
void rewrite(const Line *line, const char *text); /* a line as written another way: what fixes the error `fail` says next */
List read_file(const char *path); /* the lines of level 0 */
List read_text(const char *path, const char *text); /* the same, of a text, as if it were the file at `path` */
Tokens tokens_of(const Line *line, const char *text);
/* A sign of a def in the file HOME, before a place (`√NUMBER`) or after one (`NUMBER²`); PLACE is what the
 * sign itself is called when it is a place (`ⁿ is N`), else "". PHRASE is the def's, as written. */
typedef struct { const char *text; bool before; const char *place, *phrase; const Source *home; } Sign;
void add_sign(const Sign *sign);
const Sign *sign_beside(const Line *line, const char *s, size_t length, bool before);
void keep_name(const Source *home, const char *name, const Line *line); /* NAME, which has a sign in it, is a name in the file HOME, set on LINE */
const Line *name_line(const Source *home, const char *name); /* the first line that sets it; NULL for none */
bool said_by_sign(const List *lines, const char *name);
/* whether the token is written with no letter of English: `+`, `²`, `×` */
static inline bool is_symbol(Token token) { return token.kind == MARK || token.kind == SIGN || (token.kind == WORD && (unsigned char)token.text[0] >= 0x80); }

/* load/: words, and all that files say of them */
struct Hook; /* below: what a library's hook is given */
struct Node;
typedef enum { TREE, CCODE } Does; /* a word of lines, or of C */
typedef enum { BODY_NONE, BODY_WORDS, BODY_VERSIONS } BodyKind; /* how a word's body is read: not at all, or by a language, as lines or as versions of C */
/* what the compiler knows about a question without running it */
typedef enum { ASKS_NOTHING, ASKS_KIND, ASKS_AND, ASKS_OR, ASKS_NOT } Answers;
/* among: the kinds a value is one of; gives_places: the places whose value
 * it gives (a word written in place). A block place has no kind: given[n] is NULL. When a
 * block's line follows SET(NAME, ...) at the same indent, the name is surely set in its lines. */
typedef struct { const char *given[8]; const char *gives; List among; Line *line; unsigned gives_places;
                 int adds; /* 1 + the later place whose values its C puts in the list it gives, with ADD(PLACE), or 0 */
                 unsigned set_before; /* the block places whose line in the C comes right after SET(NAME, ...) */
                 unsigned accepts[8]; /* the kinds each place takes, as `given` says them */
                 unsigned back; /* the kinds it gives, as `gives` says them; 0 until they are read */
                 List cuts; /* of Cut: its C, when it is written where the word is used */ } Version;
/* A part of such C: as it is, or what the compiler puts there. write/cuts.c has the verbs, and says what each does. */
typedef enum { AS_IT_IS, A_SITE, A_PLACE, GIVES, ADDS, TRIES, ENDS, SETS_NAME, IS_SET } CutKind;
typedef struct { CutKind kind; int place; /* or -1 */ const char *text; /* the C as it is; for SET, the value */ int from; /* SET(NAME, PLACE): that place, or -1 */ } Cut;
typedef struct { const char *name, *value; const Line *line; /* where a hook says it */ } FactKept;
/* the value of a fact kept under NAME, the last said, or NULL; and how one is kept */
const char *fact_in(const List *facts, const char *name);
void keep_fact(List *facts, const char *name, const char *value, const Line *line);
/* the lines under a title in a word's body; OF: what its statement says, `LINE["title of"] is "proofs"` */
typedef struct { const char *of; const Line *title; List lines; } Titled;
typedef struct Word {
    Does does;
    BodyKind reads;
    List patterns; /* of Tokens */
    Line *line;    /* its header: the body is below it */
    int takes;     /* A0, A1, ... */
    int naming;    /* 1 + the place that has its name: a variable's name, which gets what the word gives; 0 when none */
    const char *has_its_name; /* `WORD["has its name"]`: that place, by its name, until the phrase is read */
    const char *c_name; /* `WORD["c name"]`: what C elsewhere calls a C word by, its places and then `where` */
    char thinness;      /* for `thin`: 0 not yet known, 1 being worked out, 2 thin, 3 not */
    unsigned written; /* a bit for each place whose value is the name written there (`WORD["is its name"]`) */
    const char *values; /* a made word: what was written */
    const char *language; /* the one it was defined in */
    const char *reader;   /* `reads`: the language whose `hook read` reads its body */
    List said;            /* of char: the lines a `hook body WORD` wrote for its body, `WORD["lines"]` */
    List instead;         /* of char: the lines a hook wrote to be read in the place of the word (`WORD["instead"]`) */
    bool declined;        /* of a statement's line, while its hook runs: it is not one of it (`LINE["is not mine"]`) */
    bool translated;      /* it wrote some: they are the body */
    const char *names[8]; /* what the arguments are called: A0, A1, ... or words in capitals */
    List literal;  /* of char: words in capitals that are part of the phrase, not arguments */
    List signs;    /* of char: signs that are places, each and then what the place is called: `ⁿ`, `N` (`WORD["signs"]`) */
    const char *sign[8]; /* for each place, the sign that is it, or NULL */
    List its_name; /* of char: places whose value is the name written there, as a text (`WORD["is its name"]`) */
    /* Places that are not values worked out before the word runs (`WORD["block"]`, `["later"]`):
     * a block is the lines indented under the line, a later place is worked out where the word's C
     * uses it. Such a word's C is written where it is used. `decides`: the place whose answer, when
     * known while compiling, leaves only the first later place (yes) or the second (no); `ends`: its
     * C may end the word it is used in, with END(VALUE). */
    List block, later; /* of char: place names */
    List changed; /* of char: the places of a def that are the caller's names, which its lines set (`WORD["is changed"]`) */
    const char *decides;
    List titled; /* of Titled: what is under each title, `proofs` too */
    List proofs; /* of Line: the lines under `Proofs:`, what always holds, for the language that reads the body */
    List needs;  /* the same over its body: what whoever uses the word shows */
    List flags;  /* of Line: what else is said there of the word and its places */
    List promises, needed;    /* of Word: the question each of them asks, made when it is needed (proofs/questions.c) */
    struct Proving *proving;  /* how far that is (inside.h) */
    List choices; bool choices_known; /* what those lines say, once it was asked (follows/choices.c) */
    unsigned changes;         /* a bit for each place whose list or table its lines change, and whether that is known (follows/steady.c) */
    bool changes_known;
    struct Word *promise_of;  /* the word whose line this one asks. The rest is of such a line: */
    int body_name[8];         /* 1 + the name of the body that each place of it is, or 0 */
    bool of_body, any_value;  /* it speaks of such a name; of a name in capitals that is no place, which is any value */
    bool proven;              /* and WHY_NOT, when it is not */
    const char *why_not;
    bool is_result;           /* `the result`: under `Proofs:`, what the def gives (`WORD["is the result"]`) */
    bool is_end;              /* `it ends`: under the `Proofs:` of a word that holds lines, `X when it ends` holds after them (`WORD["is the end"]`) */
    bool about_result;        /* what this one asks is about that: its last place is what the def gave */
    List facts; /* of FactKept: those the kernel does not know, for the language that reads the program's lines */
    bool outside;        /* what it does or gives is of the world outside the program: never kept from an earlier run */
    bool unwritten;      /* def-phrase writes its body when the whole file is read */
    bool ends;
    bool comes_back, gives_up; /* found from its body: some way through it ends; it may stop the program on purpose, itself or by a word it says */
    bool stops;          /* it never comes back: the lines after it are not come to (`WORD["stops"]`) */
    struct Word *within; /* the word it is written in, whose lines alone say it; or NULL */
    List inside;         /* of Line: the headers of the words written in it */
    unsigned around;     /* a bit for each place that is not of its phrase but of the word it is in: whoever says it gives its own */
    bool in_c;      /* its language finds C in its body, a Version for the kinds it is of (`WORD["in c"]`) */
    bool own;       /* seen only by the files of its own package (`WORD["own"]`): a step of its words */
    int sets_name;  /* 1 + the place its C writes SET(NAME, x) to, the place that has its name: the word sets the name itself; or 0 */
    unsigned tries; /* a bit for each later place its C runs with TRY(PLACE): that it cannot be worked out is no error there */
    int set_from;   /* SET(NAME, PLACE): the place whose value the name gets, or -1 */
    bool sets_first; /* each version's C starts with SET(NAME: a line that calls it surely sets the name */
    unsigned puts_in[8]; /* Kinds: for each place of a def, the kinds of item it may put in the list given there */
    bool reads_name; /* its C reads the name it sets outside SET and SETS, as `for each` does after its lines */
    unsigned keeps;  /* the places whose value its C takes over, as `add` does */
    List versions; /* of Version, for CCODE */
    struct { bool known; unsigned block, later, as_read; int decides; } places; /* of a word in C that is read: what `block_places` and the others say, looked up once */
    const Line *answered; /* the line that says one of the three below */
    Answers answers; /* a question the compiler can answer itself, */
    unsigned asks;   /* ASKS_KIND: yes when A0 is one of these kinds */
    char adds;       /* `as_c` is + or -: for two whole numbers, C's + or - with a check */
    const char *as_c; /* what it gives is what this sign makes: for two numbers, C's + - * / % < <= > or >= */
    int number;
    int c_number;    /* what its C is called by, `word12_0`: counted among the words in C alone, so a new def changes no other C */
    struct Body *body; /* for TREE */
    List headers;  /* of Line: where each phrase is written */
    bool used_while_compiling; /* by lines run while compiling, which `def-phrase check` cannot see */
    void (*read)(struct Hook *); /* its language's `hook read`: makes its body a tree */
    void (*done)(struct Hook *); /* its language's `hook done`: runs when the tree is made */
} Word;
typedef struct Program {
    List words;  /* of Word, in the order they are defined */
    List shared; /* of Line: C that a library's words share */
    List links;  /* of char: the libraries of C that the app is linked with (`LINE["links with"]`) */
    List main;   /* of Line: the program's own lines */
    const char *app;   /* what the app was called on the command line, for what to run to fix it */
    const char *state; /* the sections that are the kernel's: words, entries */
    const char *told;  /* `self` as the last run while compiling gave it back */
    List made;   /* of Word: words made for one use of a word that takes words as written */
    List mistakes; /* of Mistake: how lines are written wrong, as the libraries declare */
    List declared; /* of Declared: every entry, to say which file a line wants */
    bool reached_only; /* run while compiling: read only the bodies the lines come to */
    const Line *counted_from; /* and its file's lines are counted from this one, so that lines added above it change nothing */
    long version;      /* counts words made and changed */
    struct Proving *proving; /* what its own lines need, and nothing shows (inside.h) */
    List globals;      /* of Global */
    struct Source *top; /* the file that was asked for */
    void (*read_lines)(struct Hook *); /* `hook lines` of the language that reads the program's own lines */
    void (*done_lines)(struct Hook *); /* and its `hook done` */
    List commands; /* of a function of a Hook: `hook command` of each language the program uses, that one's first */
    List told_commands;                /* of Command: those told in def-phrase (commands/told_command.c) */
    const char *language;              /* its name */
    /* set by a reader: how a line it read is grouped, said with an error in the app; NULL: not said */
    const char *(*shown)(const struct Program *program, const Line *line, const struct Node *node);
} Program;
/* `mistake NAME`: a line written as WORDS (names in capitals take one or more words) means
 * WRITE, for the reason BECAUSE; it reaches the file that declares it and the files that use it */
typedef struct { Tokens words; const char *write, *because; struct Source *home; } Mistake;
/* an entry, as declared: `starts`, the words a line of it starts with; `reads_lines`, a language with
 * `hook lines`; for a statement, how it is written (`words`, and its names in capitals) and the facts
 * its hook in def-phrase sets: `facts` holds a fact, then its value, as the hook wrote them. A fact
 * the kernel does not know is for the language that reads the line. `title`: what it is the title of, or NULL; `says_literal`: a flag that says a word in capitals is part of the phrase. */
typedef struct { const char *kind, *name; struct Source *home; const char *starts; bool reads_lines; Tokens words; const char *names[8]; List facts; const char *title; bool says_literal; } Declared;
/* a name that words share while the app runs: one C variable */
typedef struct { const char *name; struct Source *home; unsigned kinds; int number; bool set_by_words; const Line *fixed; /* the one line that sets it, as written, or NULL when any may */ } Global;
Program *load(const char *file, const char *app);
/* writes every phrase the file's lines are read with: tabbed for a tool, else to be read */
void list_words(Program *program, bool tabbed);
Program *load_all(void);
_Noreturn void no_reader(const Line *line); /* the line's file uses no language that reads its lines: which resource it needs */
const char *c_compiler(void); /* making/compiler.c: CC, else gcc, else cc */
const char *c_name(const char *name); /* write/machines.c: NAME as a name C takes: `X₂` is `X_U2082` */
const char *place_text(const Word *word, Token slot); /* a place as its word's phrase says it: `NUMBER`, or the sign that is it, `ⁿ` */
bool beside(const Tokens *pattern, int t); /* whether token T of a phrase stands right beside the one before it: a sign and its place */
const char *phrase_text(const Word *word, size_t k); /* the k-th phrase of a word, as written */

/* hooks: C that an entry (`language`, `statement`) of a library runs while
 * the library is read. The libraries' C is made part of the compiler, once (hooks/hooks.c); it sees the kernel
 * through this header, and the kernel's functions above. */
typedef struct Hook {
    Program *program;
    Line *line;          /* the header of a word, or the line of a statement */
    Word *word;          /* the word being made (a new one); NULL for a statement */
    Word *before;        /* the word made before it, or NULL */
    const char *phrase;  /* a word's phrase as written, after its language; a hook may change it */
    const char *args[8]; /* what the names in capitals of a flag's or statement's `words` took, in order */
    List replace;        /* lines to read in the place of `line`, when a hook sets it */
    List instead;        /* of char: the same, as a hook in def-phrase writes them (`LINE["instead"]`) */
    bool in_program;     /* the line is in the program, not a library */
    bool declined;       /* a statement's hook: the line is not mine, read it as any other */
    List *lines;         /* `hook read` and `hook lines`: the lines to read, each with the lines under it */
    struct Scope *scope; /* and the names they see: a word's places first */
    List read;           /* what they read: a Statement for each line */
    struct Body *body;   /* `hook done`: the tree that was made */
    int status;          /* `hook command`: what the command exits with */
} Hook;
typedef void (*HookFunction)(Hook *);
/* a copy of `line` with NAME written as VALUE, without its first `skip` lines below */
Line *hook_substitute(const Line *line, size_t skip, const char *name, const char *value);
const char *kernel_home(void);          /* system/home.c: the folder with src/, runtime/ and KERNEL.md */
bool is_slot(const char *text, int *number);
/* where the text reaches into the kernel, `NAME[`, for the name its file uses; or NULL */
const char *reaching(const char *text, const char *name);
const char *shown_text(const Line *line);     /* the line's text for a person: as the file has it */
bool sees(const Line *line, const Word *word); /* whether the word reads the line */

/* hooks/views.c: `self` as a file has it, over `under`'s (the file of a word the lines come from) */
typedef enum { FACT_HAS_ITS_NAME, FACTS } Fact;
typedef struct { Word *word; Fact fact; int value; } Change;
Word as_seen(const Source *source, const Word *word, const char **clash);
int fact_of(const Word *word, Fact fact);
unsigned block_places(const Word *word); /* a bit for each place that is a block */
unsigned later_places(const Word *word);
unsigned changed_places(const Word *word); /* a bit for each place that is a block or later */
unsigned places_named(const Word *word, const List *names); /* a bit for each place in NAMES */
int decides_place(const Word *word);     /* the place that decides, or -1 */
const char *self_view(const Program *program, const Line *where, const List *lines, const Source *file, const Source *under);
void self_wrote(Source *file, const char *given, const char *told);

/* the tree: what a language's reader makes of lines, and what the kernel compiles */
typedef struct Scope {
    List names;
    int parameters;
    List globals; /* of Global, or NULL, for each name */
    List written; /* how a sentence writes each, when a reader calls it another way: NULL, or left out at the end, when it does not */
} Scope;
const char *name_written(const Scope *scope, int name);
typedef struct { const char *name; Global *global; } Take; /* a shared name, as a file calls it */
Global *global_of(const Scope *scope, size_t n); /* the shared name that a variable is, or NULL */
typedef enum { INTEGER, REAL, STRING_VALUE, VARIABLE, LIST_VALUE, CALL, BLOCK } What; /* BLOCK: lines, for a block place */
typedef struct Node Node;
struct Node {
    What what;
    const char *text; /* a literal as written */
    int variable;
    Word *word;
    int naming; /* a call that names, as the file of the line has the word: 1 + the place that has its name, or 0 */
    Node **at; /* arguments */
    int length;
    int id;
    List block;    /* of Statement: what runs for each item, or when a question is true */
    int from, to;  /* the tokens of the line it was read from */
    bool last;     /* a name read for the last time: what takes its value over gets it, uncopied */
    const Node *made_by; /* of a name in a proof: what gave its value, when its kind is known by that */
    unsigned shown, unshown; /* a bit for each need of WORD: proven here, on every way or on none; the rest are asked while running */
};
typedef struct { Line *line; Node *node; bool question; List block; } Statement;
Node *line_before(const Statement *s); /* what a question asks about, when it is the line before it (`it did not work?`), or NULL */
int node_numbered(void); /* kinds/bodies.c: the number of a node made now; a reader numbers each node it makes */
int node_count(void);    /* how many there are */

/* kinds/: what kinds of value can be where, worked out before running */
typedef unsigned Kinds; /* a bit for each tag of the runtime */
enum { NOTHING = 1 << 1, BOOL = 1 << 2, INT = 1 << 3, FLOAT = 1 << 4, TEXT = 1 << 5, LIST = 1 << 6, TABLE = 1 << 7, RANGE = 1 << 8, STREAM = 1 << 9 };
#define KINDS (NOTHING | BOOL | INT | FLOAT | TEXT | LIST | TABLE) /* what a value, or an item of a list, can be */
/* Where LIST is, the kinds of item those lists can hold are kept too, as kinds of their own moved
 * up: a list of whole numbers is LIST | ITEMS(INT), one that has never had an item LIST alone. They
 * grow as values are put in. A list in a list is LIST | ITEMS(LIST): what it holds is not kept. */
#define ITEMS(kinds) ((Kinds)(kinds) << 16)
#define ITEMS_OF(kinds) (((kinds) >> 16) & KINDS)
#define BASE(kinds) ((kinds) & 0xFFFF) /* the kinds, without those of items */
#define ANY (KINDS | ITEMS(KINDS))
#define LISTS (LIST | ITEMS(KINDS))
#define ONE_KIND (INT | FLOAT | TEXT | BOOL) /* items a list keeps bare when all are of one of them */
#define AS_READ (RANGE | STREAM) /* made as it is gone through: a list anywhere but in `for each` */
typedef struct Body { List lines; Scope scope; int first, last; } Body; /* its nodes are numbered first..last */
/* a word for one kind of value in each argument */
typedef struct Instance { Word *word; Body *body; Kinds *given, *variables, *nodes, result; int number; struct Instance *next; /* made at the same place */
                 bool careful, written; /* one to run under a TRY is wanted, and is written */ } Instance;
typedef struct { Program *program; List instances; /* the program's own lines first */ bool changed; Instance *made[256]; /* the same, by `made_at` */ } Types;
Types *work_out(Program *program);
void read_alone(Program *program, Word *word); /* reads the body of this one alone */
Body *read_all(Program *program); /* reads every body of the program's own package; gives that of its own lines */
Body *body_of(Word *word); /* the lines of a word, read now when they were not */
bool in_app(const Program *program, const Word *word); /* whether the word is of the program's own package */
void count_uses(const Program *program, const struct Body *main, int *uses); /* how often each word is used, by its number */
bool is_template(const Word *word); /* takes words as written and speaks of self: read for each use */
Kinds kinds_of(const Instance *instance, const Node *node);
bool reaches_def(Program *program, const List *statements); /* whether the lines, or those below them, call a def-phrase word that is not thin */
bool thin(Program *program, Word *word);  /* a def-phrase word that calls none but thin ones: one function for any kinds */
/* a question about kinds: yes, no, only the app knows, nothing reaches it yet, or not such a question */
typedef enum { NO, YES, AT_RUN, NOT_YET, NOT_ASKED } Answer;
Answer answered(const Instance *instance, const Node *node);
unsigned unchosen_places(const Instance *instance, const Node *node); /* the later places a known answer leaves out */
bool surely_ends(const Instance *instance, const Node *node); /* `finish`, or a known answer that keeps one */
int sure_version(const Word *word, const Kinds *given); /* the first version that takes all these kinds, or -1 */
bool in_place_word(const Word *word);                  /* its C is written where it is used: a later place, an END, a SET */
bool takes_as_read(const Word *word, int place);       /* a version is given a range or stream there: it is not made a list */
Kinds takes(const char *kind);  /* what a place given KIND accepts */
Kinds gives(const Version *version);
int version_for(const Word *word, const Kinds *given, bool *certain); /* the first that can; -1: none */
Instance *instance_for(Types *types, Word *word, const Kinds *given);
Kinds called(Types *types, Word *word, const Kinds *given); /* what a def gives, whichever function of it runs */
Kinds listed(Kinds kinds); /* a range or stream kept as a list */
bool sets(List *statements, int number); /* whether these lines set the name */
bool node_sets(Node *node, int number);
char *report(const Types *types); /* what was worked out, to be read */
#define MOST 16 /* more combinations than this share one function that takes anything */

/* follows/numbers.c */
bool worked_out(const char *sign, double a, double b, double *out); /* what a sign of C makes of two numbers, a question 1 or 0; false when it is not known */

/* write/ */
char *translate(Program *program);

/* hooks/comptime.c: def-phrase that runs while compiling */
Line *line_of(const Line *where, const char *text);
/* what `lines` say, run with `self` made of the records of `state`; `program->told` is set */
const char *compile_time(Program *program, const Line *where, List lines, const char *state);
/* packages/: fetched from git repositories: a chapter of a book, or a whole repository */
typedef struct { const char *name, *address; } Book; /* `lib from github.com/someone/words` */
typedef struct Package {
    const char *path, *version, *folder; /* path: its address, with the chapter */
    const char *book, *chapter;          /* chapter: "" for a whole package */
    List needs, names; /* of Package, of char: the ones it may use, and what it calls each */
    List books;        /* of Book: those its package.txt names */
    bool shelf;        /* a chapter of a book the app uses, that the app does not list: found, not used */
} Package;
const char *name_for(const Package *where, const Package *in);        /* what a file of WHERE writes for IN */
const char *why_not_there(const Package *where, const char *name);    /* why a book it names has no such library; NULL when it names none */
const char *after_name(const char *name, const char *prefix);         /* `random` of `lib/random` after `lib`; NULL when it does not start so */
const char *package_cache(void);
void use_packages(const char *folder); /* reads package.txt and package.sum; fetches nothing */
extern bool bodies_to_write; /* load/word.c: a language's command reads the program: a word with only a comment under it is left out */
extern bool reading_only; /* packages/built.c: a command that only reads a file: it may be in a package with no package.txt */
const Package *app_package(void);
List package_list(void);                  /* of Package: the app's own first */
const Package *package_of(const char *file); /* the one a file is in: the app, for what is in no other */
bool in_package(const char *file);          /* a file of a package other than the app's */
const Package *home_package(const Source *source); /* the same two for a file that is read: the disk is asked once */
bool in_library(const Source *source);
void new_package(const char *folder, const char *library); /* NULL when none is said, which is an error */
void add_package(const char *folder, const char *what, const char *alias);
void remove_package(const char *folder, const char *path);
void install_packages(const char *folder);
void list_packages(const char *folder);
const char *app_folder(const char *file); /* load/files.c: where an app's package.txt is: its folder, or the nearest above with a package.txt */
const char *start_of(const char *folder); /* packages/manifest.c: the file a package starts in, from its `start` line, or NULL */
const char *use_name(const char *from, const char *path); /* load/files.c: what a file at `from` writes to use the file `path` */
bool build_c(const char *c, const char *out, const char *flags); /* making/making.c */
const char *kept_program(const char *kind, size_t most, const char *c, const char *flags, const Line *where, const char *wrong); /* making/keeping.c */
#define HASH 14695981039346656037ull
unsigned long long hash_of(const char *text, unsigned long long hash); /* hooks/hooks.c */
unsigned long long hooks_hash(unsigned long long hash); /* hooks/hooks.c: of the hooks this run asked for so far */
const char *cache_folder(void);
char *contents(const char *path);
List comment_over(const char *path, int number); /* source/raw.c: the lines of the comment over a line of a file */
bool comment_under(const char *path, int number); /* source/raw.c: whether a comment is indented under a line of a file */
bool is_title(const char *text); /* a word with a capital, and a colon: `Proofs:`, which a library declares (a statement with `LINE["title of"]`) */
const char *literal_flag(const Program *program, const Line *line, const char *name);
const List *titled(const Word *word, const char *of); /* of Line: what is under that title of the word, or NULL */
/* For a language that finds C in a body (`WORD["in c"]`): a version of the word whose C is the lines under LINE. The language says
 * what it is given and gives, by the names of kinds (`kind_named`, NULL when it is none) */
Version *version_added(Word *word, Line *line);
const char *kind_named(const char *name);
const char *title_of(const Program *program); /* the title over what always holds of a word: `Proofs:` */
bool comment_after(const char *path, int number); /* and whether one comes right after it */
const char *more_uses(const char *file, int number, const char *said); /* source/lacking.c: the other resources a file needs */ /* hooks/hooks.c: a file's text, "" when it cannot be read */
#endif
