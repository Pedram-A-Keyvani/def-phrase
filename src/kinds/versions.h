/* What a word in C takes and gives, as its versions say. */
#ifndef VERSIONS_H
#define VERSIONS_H
#include "../tree.h"

Kinds given_back(const Word *word, const Kinds *given); /* every version that the kinds may reach gives what it gives */
Kinds kinds_set(const Word *word, const Kinds *given);  /* what the name its C sets can hold */
#endif
