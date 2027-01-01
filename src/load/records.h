/* Records: how the compiler gives a table to lines in def-phrase. Each is a line, `DEPTH NAME KIND VALUE` with tabs between: KIND is
 * `t` for a table and `l` for a list, whose items are the records a step deeper, `s` for a text, `i` for a whole number, and `b` for
 * yes or no. An item of a list has no name. */
#ifndef RECORDS_H
#define RECORDS_H
#include "../inside.h"

static inline void add_table(Text *out, int depth, const char *name) { add(out, "%d\t%s\tt\t\n", depth, name); }
static inline void add_list(Text *out, int depth, const char *name) { add(out, "%d\t%s\tl\t\n", depth, name); }
static inline void add_text(Text *out, int depth, const char *name, const char *value) { add(out, "%d\t%s\ts\t%s\n", depth, name, escaped(value)); }
static inline void add_number(Text *out, int depth, const char *name, size_t value) { add(out, "%d\t%s\ti\t%zu\n", depth, name, value); }
static inline void add_truth(Text *out, int depth, const char *name, bool value) { add(out, "%d\t%s\tb\t%d\n", depth, name, value); }
static inline void add_item(Text *out, int depth, const char *value) { add_text(out, depth, "", value); }
static inline void add_texts(Text *out, int depth, const char *name, const List *texts) {
    add_list(out, depth, name);
    each(const char, text, texts) add_item(out, depth + 1, text);
}
#endif
