/* A word of lines for the kinds it is given: each is a function of the app. */
#ifndef INSTANCES_H
#define INSTANCES_H
#include "../tree.h"

/* the functions a word is made as, for the kinds it is given: what each place can be in each */
typedef struct {
    int count;       /* how many there are to choose from, by the tags as the app runs */
    int ways[8];     /* of each place, */
    Kinds at[8][12]; /* and what it is in each */
    Kinds split[8];  /* the kinds of item that a list there is told by */
} Functions;
Functions functions_for(Program *program, Word *word, const Kinds *given);
Instance *function_at(Types *types, Word *word, const Functions *all, int n, Kinds *takes); /* the n-th, and the kinds it takes */
#endif
