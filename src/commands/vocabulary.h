/* Words as records. */
#ifndef VOCABULARY_H
#define VOCABULARY_H
#include "../tree.h"

enum { USES_NOT_COUNTED = -1 };
void tell_word(Text *out, int depth, const Program *program, const Word *word);      /* how it is said and what it is, wherever it comes from */
void tell_own_word(Text *out, int depth, const Word *word, int uses, int *said); /* and what more there is of one that the program defines */
#endif
