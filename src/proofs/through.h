/* Going through lines as they would run. WAYS are those so far; one that ends the word goes to ENDED, any other to NEXT. */
#ifndef THROUGH_H
#define THROUGH_H
#include "ways.h"

/* running.c */
List ways_through(Word *word, const Body *body); /* to the end of the body of WORD, or of the program when that is NULL */
void run_lines(const List *lines, List *ways, List *ended);

/* gives.c */
const Node *given_once(const Node *node, Way *way);            /* what NODE gives, this time */
const Node *sets_to(const Node *node, Way *way, int *name);    /* what it sets a name to, when that is plain, or NULL */
void know_ended(const Node *node, Way *way);                   /* what its word says holds once it ended */

/* needed.c */
typedef struct { const Line *line; const char *said; } Unshown; /* a need of what a line uses, that nothing shows */
void needs_of(const Node *node, Way *way); /* of each phrase in NODE, shown or not */

/* loops.c */
void go_around(const Node *node, Way *way, List *next, List *ended); /* a word with lines under it */
const char *not_so_where_it_ends(Word *line, const List *ways);      /* why a line about names of the body is not proven, or NULL */
#endif
