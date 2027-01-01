/* The lines of a file as they stand, and which of them are comments. */
#ifndef RAW_H
#define RAW_H
#include "../load/texts.h"

typedef struct { const char *text; int indent; bool comment; } Raw; /* its text with its indentation; a line of a comment, or the marks under one */
typedef struct { Raw *at; int length, room; } Raws;
Raws raw_lines(const char *path, const char *text, size_t length);

static inline const char *said_by_raw(const Raw *raw) { return raw->text + raw->indent; }
static inline bool is_empty(const Raw *raw) { return !*said_by_raw(raw); }
void raw_remembers(void);
#endif
