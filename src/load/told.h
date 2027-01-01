/* Hooks in def-phrase, and the lines that hooks write. */
#ifndef TOLD_H
#define TOLD_H
#include "loading.h"

void run_told(Loading *loading, const Slot *slot, Hook *hook);
void write_out(Loading *loading, List *lines, const Line *header); /* LINES, under HEADER, with those that statements write in the place of their own */
void write_body(Word *word, const Entry *language);                /* what a language's `hook body` wrote is the word's body */
#endif
