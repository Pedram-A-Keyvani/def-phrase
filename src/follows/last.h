/* When all answers of a choice but one are known not to be so, the last is. */
#ifndef LAST_H
#define LAST_H
#include "world.h"

bool matches(const Node *pattern, int n, int *places); /* thing N is PATTERN, with these in its places; -1 in one is filled in */
void say_always(const Choice *choice);                 /* one with a single answer */
void say_last(const Choice *choice, int from, int n);  /* thing N is why the answer FROM is not so */
#endif
