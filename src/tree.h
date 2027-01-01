/* Small questions about the tree that a reader makes of lines. */
#ifndef TREE_H
#define TREE_H
#include "load/texts.h"

static inline bool has_bit(unsigned bits, int n) { return bits & 1u << n; }
static inline bool is_call(const Node *node) { return node->what == CALL; }
/* the name that NODE, the call of a word that names, gives a value; -1 for any other */
static inline int named_by(const Node *node) { return is_call(node) && node->naming ? node->at[node->naming - 1]->variable : -1; }
#endif
