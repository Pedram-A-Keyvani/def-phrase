/* `self`: the language as the kernel has it, as tables that lines run while compiling can read and change. */
#ifndef SELF_H
#define SELF_H
#include "loading.h"

/* Runs LINES while compiling, for the file of WHERE. DEFINITION: the word being made, or NULL */
void run_self(Loading *loading, const Line *where, List lines, Word *definition);
const char *state_of(const Loading *loading, const Source *source, const Word *definition); /* as records */
#endif
