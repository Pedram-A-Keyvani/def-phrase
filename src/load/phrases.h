/* How the phrase of a word is written: `add ITEM to LIST`. */
#ifndef PHRASES_H
#define PHRASES_H
#include "../inside.h"

bool is_argument(Token token);                 /* a name in capitals, which takes what is written there */
static inline bool is_named(Token token) { return token.kind == WORD && is_argument(token); }
void add_phrase(Word *word, Line *line, const char *text); /* one more way to say WORD, and its places */
const char *phrase_of(const Word *word, const Tokens *phrase); /* as written, for a record */
#endif
