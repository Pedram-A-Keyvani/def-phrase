/* Whole numbers that stay small, so that C's own + and - do for them. */
#ifndef STEPS_H
#define STEPS_H
#include "writer.h"

bool is_small(const Writer *w, const Node *node);
#endif
