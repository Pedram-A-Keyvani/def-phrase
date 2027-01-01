/* A line as a choice: one of its answers is so. */
#ifndef CHOICES_H
#define CHOICES_H
#include "../tree.h"

enum { MOST_ANSWERS = 12 };
typedef struct {
    Known one[MOST_ANSWERS]; /* each a call */
    int length;
    Word *from;   /* whose line it is, of any values: its places. NULL for what is only known here, of the values it names */
    Word *line;
} Choice;

bool add_answers(Choice *choice, const Node *node, bool truth); /* false when it is none */
const List *choices_of(Program *program, Word *word);           /* of Choice: what the lines under its `Proofs:` say */
static inline bool is_of_two(const Word *word) { return word->answers == ASKS_AND || word->answers == ASKS_OR; }
#endif
