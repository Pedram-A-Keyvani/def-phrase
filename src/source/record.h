/* An error as a tool reads it. */
#ifndef RECORD_H
#define RECORD_H
#include "../load/texts.h"

typedef struct {
    const Line *line;    /* NULL when it is in none */
    const char *message;
    const char *note;    /* help for fixing it, or NULL */
    const List *rewrites; /* of Rewrite: lines written another way that fix it */
} Problem;
typedef struct { const Line *line; const char *text; } Rewrite;

void print_record(const Problem *problem); /* with a tab between its fields: file, line, message, and the resources that would fix it, apart by `|` */
void print_json(const Problem *problem);
#endif
