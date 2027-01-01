/* Names that words share while the app runs: each is one C variable. */
#ifndef SHARED_H
#define SHARED_H
#include "writer.h"

void shared_known(const Types *types);           /* which a word's lines can set; an error for one that is set once and for all, and is not */
void declare_shared(Text *out, const List *globals);
void unset_shared(Text *out, const List *globals), drop_shared(Text *out, const List *globals);
#endif
