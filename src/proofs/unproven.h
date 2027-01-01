/* Why a line under `Proofs:` is not proven. */
#ifndef UNPROVEN_H
#define UNPROVEN_H
#include "../tree.h"

const char *why_not_proven(Word *word, Word *line, const List *ways); /* WAYS: to the end of the body; NULL when it is proven */
#endif
