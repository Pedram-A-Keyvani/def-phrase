/* Values in C. Where a value can only be a whole number, a number or a truth, it is a plain C one; anything else is a dl_value. A
 * function borrows what it is given, and what it gives is the caller's. */
#include <stdio.h>
#include <stdlib.h>
#include "values.h"

/* ---- kinds: each at the number of its bit */
static const InC kinds_in_c[] = {
    {"value", NULL, "dl_value", NULL, NULL},
    {"nothing", "DL_NOTHING", "void", NULL, NULL},
    {"bool", "DL_BOOL", "bool", "i", "dl_bool"},
    {"int", "DL_INT", "int64_t", "i", "dl_int"},
    {"float", "DL_FLOAT", "double", "f", "dl_float"},
    {"text", "DL_TEXT", "dl_text", "text", "dl_of_text"},
    {"list", "DL_LIST", "dl_list", "list", "dl_of_list"},
    {"table", "DL_TABLE", "dl_table", "table", "dl_of_table"},
    {"range", "DL_RANGE", "dl_value", NULL, "dl_of_range"},
    {"stream", "DL_STREAM", "dl_value", NULL, NULL},
};
const InC *in_c(Kinds kind) { return &kinds_in_c[__builtin_ctz(kind)]; }
const InC *in_c_named(const char *name) {
    if (!strncmp(name, "list", strlen("list"))) return in_c(LIST); /* `list of int` too */
    for (size_t k = 0; k < sizeof kinds_in_c / sizeof *kinds_in_c; k++)
        if (same(kinds_in_c[k].name, name)) return &kinds_in_c[k];
    return in_c(NOTHING);
}
bool is_plain(Kinds kinds) { return kinds == INT || kinds == FLOAT || kinds == BOOL; }
const char *held_as(Kinds kinds) { return is_plain(kinds) ? in_c(kinds)->type : "dl_value"; }
const char *empty_of(Kinds kinds) { return is_plain(kinds) ? "0" : "dl_nothing()"; }
bool never_shared(Kinds kinds) { return kinds && !(kinds & ~(INT | FLOAT | TEXT | BOOL | NOTHING)); }

/* ---- a value as C */
const char *box(const char *name, Kinds kinds) { return is_plain(kinds) ? form("%s(%s)", in_c(kinds)->boxed, name) : name; }
/* a kind worked out wrongly stops the program */
static const char *checked(const char *boxed, Kinds kind) { return form("dl_sure(%s, %s)", boxed, in_c(kind)->tag); }
const char *as_kinds(Value value, Kinds to) {
    const char *boxed = box(value.name, value.kinds);
    if (!is_plain(to)) return boxed;
    return value.kinds == to ? value.name : form("%s.as.%s", checked(boxed, to), in_c(to)->field);
}
const char *unboxed(const char *boxed, Kinds have, Kinds wanted) {
    if (wanted == ANY || wanted & AS_READ) return boxed;
    bool sure = BASE(have) == BASE(wanted);
    return form("%s.as.%s", sure ? boxed : checked(boxed, wanted), in_c(wanted)->field);
}
const char *as_given(Value value, Kinds wanted) {
    return is_plain(wanted) ? as_kinds(value, wanted) : unboxed(box(value.name, value.kinds), value.kinds, wanted);
}
const char *truth_of(Value value) { return form(is_plain(value.kinds) ? "(%s != 0)" : "dl_truth(%s)", value.name); }

const char *quoted(const char *text) {
    char *out = take(4 * strlen(text) + 3), *end = out; /* a letter takes four at most: `\303` */
    *end++ = '"';
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) {
        if (*c == '"' || *c == '\\') *end++ = '\\', *end++ = *c;
        else if (*c < 32 || *c >= 127 || *c == '?') end += sprintf(end, "\\%03o", *c);
        else *end++ = *c;
    }
    *end++ = '"', *end = 0;
    return out;
}

/* ---- the frame of a TRY */
static int number_of(const char *name) { /* 5 of `t5`; -1 for what is no value of the line's own */
    const char *digits = name + 1;
    if (*name != 't' || !*digits || digits[strspn(digits, "0123456789")]) return -1;
    return atoi(digits);
}
const char *holding(Writer *w, const char *name) {
    Frame *frame = &w->frame;
    int n = number_of(name);
    if (!frame->careful || n < 0) return "";
    while (frame->slots.length <= (size_t)n) push(&frame->slots, NULL);
    if (!frame->slots.at[n]) frame->slots.at[n] = (void *)++frame->held;
    return form("held[%zu] = %s;\n", (size_t)frame->slots.at[n] - 1, name);
}
void holds(Writer *w, const char *name) { add(&w->out, "%s", holding(w, name)); }
void gone(Writer *w, const char *name) {
    const Frame *frame = &w->frame;
    int n = frame->careful ? number_of(name) : -1;
    if (n < 0 || (size_t)n >= frame->slots.length || !frame->slots.at[n]) return;
    add(&w->out, "held[%zu].tag = DL_UNSET;\n", (size_t)frame->slots.at[n] - 1);
}

/* ---- holding a value */
Value fresh(Writer *w, Kinds kinds, const char *value) {
    const char *name = form("t%d", w->next++);
    bool plain = is_plain(kinds);
    add(&w->out, "%s %s = %s;\n", held_as(kinds), name, value);
    if (!plain) holds(w, name);
    return (Value){name, !plain, kinds, 0};
}
void release(Writer *w, Value value) {
    if (!value.owned || is_plain(value.kinds)) return;
    gone(w, value.name);
    add(&w->out, "dl_drop(%s);\n", value.name);
}
/* at the last read of a name, its own value: the name is unset */
static Value moved_out(Writer *w, Value value) {
    int name = value.moves - 1;
    const Value got = fresh(w, value.kinds, form("v%d", name));
    add(&w->out, "v%d = dl_unset();\n", name);
    return got;
}
const char *owned(Writer *w, Value value, Kinds to) {
    if (is_plain(to)) return as_kinds(value, to);
    if (value.moves) value = moved_out(w, value);
    if (value.owned) gone(w, value.name);
    const char *boxed = as_kinds(value, to);
    if (value.owned || is_plain(value.kinds)) return boxed;
    const char *copied = fresh(w, to, form("dl_keep(%s)", boxed)).name;
    gone(w, copied);
    return copied;
}
Value fixed_text(Writer *w, const char *text) {
    const char *name = form("text%d", w->texts++);
    add(&w->fixed, "__attribute__((used)) static dl_value %s;\n", name);
    add(&w->setup, "%s = dl_fixed(%s, %zu);\n", name, quoted(text), strlen(text));
    return borrowed(name, TEXT);
}

/* ---- names of the program */
Kinds variable_kinds(const Writer *w, int n) {
    const Global *global = global_of(scope_of(w), n);
    return global ? global->kinds : w->instance->variables[n];
}
void set_name(Writer *w, int n, Value value) {
    Kinds kinds = variable_kinds(w, n);
    const char *new = as_kinds(value, kinds);
    if (value.owned) gone(w, value.name);
    if (is_plain(kinds)) add(&w->out, "v%d = %s; has%d = true;\n", n, new, n);
    else add(&w->out, "{ dl_value old = v%d; v%d = %s; dl_drop(old); }\n", n, n, new);
}
const char *site(Writer *w) {
    if (w->handed) return "where"; /* an error is reported where this word is used */
    const Line *line = w->line, *from = w->program->counted_from;
    bool library = in_library(line->source);
    const char *read = library || !w->program->shown ? NULL : w->program->shown(w->program, line, w->root); /* how the line is grouped */
    int number = line->number - (from && from->source == line->source ? from->number : 0), n = w->sites++;
    add(&w->fixed, "static const dl_site site%d = {%s, %d, %s, %d, %s};\n", n, quoted(line->file), number, quoted(shown_text(line)), library, read ? quoted(read) : "0");
    return form("&site%d", n);
}

/* ---- C that goes inside other C */
Aside aside(Writer *w) {
    const Aside before = {w->out, w->line, w->root, w->calls};
    w->out = (Text){0};
    return before;
}
const char *back_from(Writer *w, Aside before) {
    const char *written = w->out.at ? w->out.at : "";
    w->out = before.out, w->line = before.line, w->root = before.root, w->calls = before.calls;
    return written;
}
