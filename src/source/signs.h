/* Signs: what a def writes right beside a place. */
#ifndef SIGNS_H
#define SIGNS_H
#include "../load/texts.h"

bool is_name_here(const Line *line, const char *text, const char *s, size_t length); /* the LENGTH letters at S, of TEXT: a name of the line's file, whatever signs are in it */
void signs_remember(void);
#endif
