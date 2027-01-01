/* Using a word that is a function of C: one of def-phrase, or a machine. */
#ifndef CALLS_H
#define CALLS_H
#include "values.h"

/* VALUES are what its places are given; RESULT, the kinds that what it gives is held as. */
Value call_word(Writer *w, Node *node, Value *values, Kinds result);    /* a word of lines */
Value call_machine(Writer *w, Node *node, Value *values, Kinds result);
bool is_handed(Writer *w, const Instance *instance);                     /* the function is handed the place that uses it */
#endif
