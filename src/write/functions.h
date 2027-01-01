/* A word of lines as a function of C. */
#ifndef FUNCTIONS_H
#define FUNCTIONS_H
#include "writer.h"

const char *signature(Writer *w, const Instance *instance);
void write_function(Writer *w, Instance *instance);
void write_program(Writer *w); /* the program's own lines: `program` */
#endif
