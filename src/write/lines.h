/* Lines, and the values in them. */
#ifndef LINES_H
#define LINES_H
#include "values.h"

Value value_of(Writer *w, Node *node);
void write_lines(Writer *w, const List *lines, Kinds result);   /* RESULT: how the value of the last line that has one is held, or 0 when it goes nowhere */
void surely_set(Writer *w, const Statement *line);              /* the name that a word of the line sets has a value after it */
#endif
