/* What is known while files are read: the parts of `load/` share it. */
#ifndef LOADING_H
#define LOADING_H
#include "../inside.h"

/* One hook: C, compiled when it is first needed with the others not yet compiled; or def-phrase. */
typedef struct {
    Line *code;             /* `hook define`, with the hook under it */
    HookFunction function;  /* its C, once compiled */
    const char *name;       /* of one in def-phrase: what it calls the table of what is being made, `WORD`; NULL for C */
    const char **arguments; /* what it calls each thing it took: the entry's names in capitals */
} Slot;

/* What a library declares: a `language`, a `statement` or a `mistake`. A statement about a word is a `flag`. */
typedef struct {
    const char *kind, *name;
    Source *home;             /* the file that declared it: it reaches that file and those that use it */
    Tokens words;             /* how it is written: its name, or its `words` */
    const char *arguments[8]; /* the names in capitals there, in order */

    Slot *define, *line;      /* said of a word; said of a line */
    Slot *does;               /* the C beside one of them in def-phrase that only sets facts: they say it for a reader or a tool, it does it */

    /* a language */
    Slot *body;               /* writes a word's body in other words */
    Slot *read, *lines;       /* reads a word's body; reads a program's lines */
    Slot *done;               /* runs after either */
    Slot *page;               /* lays out the lines of a file, before any is read */
    Slot *command;            /* the commands of `def-phrase` it knows */
    List told;                /* of Line: `hook command NAME from FILE`, with what it does under it */

    /* a statement or a flag */
    const char *title;        /* it is a title in a word's body: of what, `proofs` for what always holds */
    bool writes;              /* it writes lines in its place, in a word's body too */
    bool says_sign;           /* it says a sign is a place: only a sign is written there */

    /* a mistake */
    const char *write, *because; /* what is meant, and why */
} Entry;

typedef struct {
    Program *program;
    List files;   /* of Source: those read, or being read */
    List entries; /* of Entry */
    List pending; /* of Slot: C that is not compiled yet */
    Word *last;   /* the word defined last */

    size_t writers; /* how many statements write lines */
    size_t written; /* how often lines were written, since a line that was not */

    const Hook *hook;         /* the hook in def-phrase that runs now, */
    const char *const *took;  /* and what it calls what it took */
} Loading;

/* A file, while its lines are read one after another. */
typedef struct {
    Loading *loading;
    Source *source;
    bool is_program;          /* not a library */
    List lines;
    size_t at, next;          /* the line being read, and the one after it: the same one again when others took its place */
    List waiting;             /* of Line: `self[...]` lines one after another run together */
    Word *open;               /* its phrases wait for the body they share */
    const Entry *open_language;
    List unwritten;           /* of Unwritten: words whose bodies def-phrase writes, once all are known (word.c) */
} Page;

typedef enum { A_LIBRARY, THE_PROGRAM } Role;
Source *load_file(Loading *loading, const char *path, Role role);     /* load.c */
void in_place_of(Page *page, List lines, Source *home);               /* LINES, which HOME wrote, are read instead of the line being read */
#endif
