/* Sentences as records. */
#ifndef SENTENCES_H
#define SENTENCES_H
#include "../tree.h"

void tell_block(Text *out, int depth, const List *lines); /* of Line: as written, each with those under it */
/* of Statement: what each says. SAID has a 1 put in it for each word they say, by its number */
void tell_sentences(Text *out, int depth, const char *name, const List *statements, int *said);
#endif
