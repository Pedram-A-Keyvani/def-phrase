/* A word whose C is written where it is used. */
#ifndef IN_PLACE_H
#define IN_PLACE_H
#include "values.h"

Value write_in_place(Writer *w, Node *node, Value *values, Kinds result);
void leave_word(Writer *w); /* C that ends the word being written */
#endif
