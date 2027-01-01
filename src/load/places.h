/* The places of a word, and whether its lines use them. */
#ifndef PLACES_H
#define PLACES_H
#include "loading.h"

void add_places_around(Loading *loading, Word *word, const Entry *language); /* of the word it is written in */
void places_used(Loading *loading, const Word *word);                        /* an error for one that nothing uses */
void places_apart_in_c(const Word *word);                                    /* an error for two with one name there */
#endif
