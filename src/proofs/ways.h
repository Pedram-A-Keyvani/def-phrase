/* A way through lines, and what is known on it. */
#ifndef WAYS_H
#define WAYS_H
#include "questions.h"

/* A name stands for the value it was last given: a value as it was then, which nothing changes. */
typedef struct {
    List facts;         /* of Known */
    const Node **names; /* of each name, its value; NULL when it was never asked for */
    const Node *gives;  /* what its last line gave, or NULL */
    bool unclear;       /* it gives something, but what is not known */
} Way;

/* where the proof is: in which word, */
typedef struct {
    const Types *types;
    Program *program;
    Word *word;  /* NULL for the program's own lines */
    Proving *of;
    Word *waits; /* one that is being proven too, and was needed */
    int fresh;   /* how many values were made that nothing is known of */
} Now;
/* and at which of its lines */
typedef struct {
    const Scope *scope;
    Kinds *kinds; /* of each name */
    const Line *line;
    bool asks;    /* what is needed is asked: this time around is the last */
} Place;
extern Now now;
extern Place here;

/* ---- values */
const Node *some_value(const char *name);       /* a new one, that nothing is known of */
const Node *stands_for(Way *way, int name);       /* what the name stands for */
const Node *now_is(const Node *node, Way *way); /* NODE with what its names stand for */

/* ---- what is known */
bool shown_here(Known goal, const List *facts);
bool told_is_shown(Told told, const List *facts); /* SAID is, where WHEN holds as well */
void know_needs(List *facts, Word *word);         /* what the word needs holds in its lines */

/* ---- ways */
Way *another(const Way *way);
Way *as_one(const List *ways);                  /* what is so on every one of them */
void forget(Way *way, int name);
void forget_set(Way *way, const Node *node);    /* every name NODE sets or changes */
void may_change(Way *way, const Node *node);    /* and the lists and tables it may change */
#endif
