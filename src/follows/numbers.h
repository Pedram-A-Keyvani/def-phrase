/* Numbers that are written, or worked out of such. */
#ifndef NUMBERS_H
#define NUMBERS_H
#include "../tree.h"

bool number_in(const Node *node, double *number); /* a question is 1 or 0; false when something in it is not known */
bool compares(const Word *word);                  /* its C is `<`, `>`, `<=` or `>=` */
bool compared(const Word *word, double a, double b);
#endif
