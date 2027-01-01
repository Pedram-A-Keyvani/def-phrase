/* Small steps on texts and lines. */
#ifndef TEXTS_H
#define TEXTS_H
#include <string.h>
#include "../inside.h"

static inline bool same(const char *a, const char *b) { return !strcmp(a, b); }
static inline bool is_name_char(char c) {
    return c == '_' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
bool starts(const char *text, const char *word, const char **rest);     /* TEXT is WORD, a space, and REST */
const char *replaced(const char *text, const char *name, const char *value); /* each NAME in it, as a whole word, is VALUE */
bool mentioned(const List *lines, const char *name);                    /* they have NAME, as a whole word */
bool mentioned_in(const Line *line, const char *name);
bool has_item(const List *list, const void *item);

const char *folder_of(const char *path);    /* `.` for a name alone */
const char *last_name(const char *path);    /* after the last `/` */
bool is_def_file(const char *name);

char *unescaped(const char *text);          /* what `escaped` was given */
List spliced(List lines, size_t at, List with); /* WITH in the place of the line at AT */
void set_within(const List *lines, Word *word);
void set_source(List *lines, Source *source);
#endif
