/* What a line asks: a need of a word, or a line under its `Proofs:`. */
#ifndef QUESTIONS_H
#define QUESTIONS_H
#include "../tree.h"

typedef struct { const Node *said, *when; } Told; /* `SAID when WHEN`, or SAID alone; no SAID when the line is not one question */
Told told_by(Word *line);
Told told_with(Told told, const Node *const *places, int takes);                         /* these in its places */
Told told_of_what_it_gives(Told told, const Word *line, const Word *word, const Node *gives); /* GIVES for what WORD gives */
Known known_of(Told told);

static inline Known it_is(const Node *question) { return plain_known(question, true); }
static inline Known it_is_not(const Node *question) { return plain_known(question, false); }

const Line *asking_line(const Word *asked);           /* the one that asks it */
bool at_the_end(const Node *when);                /* `when it ends` */
bool speaks_of(const Node *node, int place);
bool says_of_itself(const Node *node, const Word *word); /* NODE has the word's own phrase, of its own places */

const char *spelled(const Node *node);
const char *spelled_known(Known known); /* `A is not more than B`, or `not (...)` */
#endif
