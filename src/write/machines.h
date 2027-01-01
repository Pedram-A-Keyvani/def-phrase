/* Machines: words in C, as functions of C. */
#ifndef MACHINES_H
#define MACHINES_H
#include "writer.h"

void write_machine(Text *out, const Word *word);      /* a function for each version, and one that picks by the values */
void write_c_name(Text *out, const Word *word);       /* what C elsewhere calls it by, when it has such a name */
#endif
