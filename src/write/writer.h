/* What is known while C is written: the parts of `write/` share it. */
#ifndef WRITER_H
#define WRITER_H
#include <string.h>
#include "../inside.h"

/* A value, as the C being written has it. */
typedef struct {
    const char *name; /* the C that is it */
    bool owned;       /* it is the line's own: to be dropped, or given on */
    Kinds kinds;      /* 0: no value ever gets here */
    int moves;        /* the name n + 1, read here for the last time: what takes the value over takes the name's own; or 0 */
} Value;

/* Under a TRY, what the C holds is in a frame too, for as long as it holds it: an error lets go of it from there. */
typedef struct {
    bool careful; /* what is written runs under a TRY */
    List slots;   /* where in the frame `t5` is, for each such value: 1 + its place, or NULL */
    size_t held;  /* how many places there are */
} Frame;

typedef struct {
    Program *program;
    Types *types;

    /* what is written, in the order it goes in the file */
    Text fixed;    /* places in the program and texts, which never change */
    Text trying;   /* the functions that run under a TRY: their prototypes, */
    Text out;      /* and, where the writing is now, */
    Text tries;    /* the functions that TRY itself runs */
    Text setup;    /* what `main` does first */
    int sites, texts, trials; /* how many of each */

    /* the function */
    Instance *instance;
    int next;      /* the number of its next value, `t5` */
    bool handed;   /* it is handed the place that uses it, `where`, for its errors */
    bool *sure;    /* for each name: a line before this one, in this block or one around it, set it */
    bool ends;     /* a line of it ends the word: `goto end` */
    bool apart;    /* it is one that TRY runs: ending the word is told to where the TRY is */
    List open;     /* of char: the lists that the loops around this line hold */
    Frame frame;

    /* the line */
    Line *line;
    const Node *root;
    bool calls;    /* it calls a def-phrase word */
    Kinds gives;   /* what the line that a question asks about gives its body, or 0 */
} Writer;

static inline bool same(const char *a, const char *b) { return !strcmp(a, b); }
static inline bool has_bit(unsigned bits, int n) { return bits & 1u << n; }
static inline const Scope *scope_of(const Writer *w) { return &w->instance->body->scope; }
/* the name that NODE, the call of a word that names, gives a value; -1 for any other */
static inline int named_by(const Node *node) { return node->what == CALL && node->naming ? node->at[node->naming - 1]->variable : -1; }
#endif
