/* The C compiler. */
#ifndef COMPILER_H
#define COMPILER_H
#include "../inside.h"

void with_its_c_compiler(const char *itself); /* takes the one that came with this compiler, when there is one */
const char *compiler_stamp(void);             /* the C compiler as it is now: another when a new one is installed */
const char *needs_make(void);                 /* what to say after an error, when it may be for want of `make`; else "" */
#endif
