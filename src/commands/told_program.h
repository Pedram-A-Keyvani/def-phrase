/* What a command told in def-phrase is given. */
#ifndef TOLD_PROGRAM_H
#define TOLD_PROGRAM_H
#include "../inside.h"

const char *program_told(Program *program, const Command *command, const char *const *given); /* GIVEN: the command and its words, and NULL after them */
#endif
