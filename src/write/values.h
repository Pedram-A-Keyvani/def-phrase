/* Values in C: how each kind is held, and who lets go of it. */
#ifndef VALUES_H
#define VALUES_H
#include "writer.h"

/* ---- kinds */
typedef struct {
    const char *name;  /* as a machine says it, `int` */
    const char *tag;   /* of a dl_value that has one; NULL for any value */
    const char *type;  /* as C holds it */
    const char *field; /* where a dl_value has it, `as.i`; NULL when it is used as a dl_value */
    const char *boxed; /* what makes a dl_value of it; NULL when it is one */
} InC;
const InC *in_c(Kinds kind);              /* of several kinds, the first; a list is a list, whatever its items */
const InC *in_c_named(const char *name);
bool is_plain(Kinds kinds);               /* a number or a truth, and nothing else: a plain C one */
const char *held_as(Kinds kinds);         /* the C type of a name that holds them */
const char *empty_of(Kinds kinds);

/* ---- a value as C */
const char *box(const char *name, Kinds kinds);              /* as a dl_value */
const char *as_kinds(Value value, Kinds to);                 /* as a name of kinds TO holds it */
const char *as_given(Value value, Kinds wanted);             /* as a machine takes it */
const char *unboxed(const char *boxed, Kinds have, Kinds wanted);
const char *truth_of(Value value);
bool never_shared(Kinds kinds);                              /* no list and no table: nothing can change in it */
const char *quoted(const char *text);                        /* a text of C */

static inline Value borrowed(const char *name, Kinds kinds) { return (Value){name, false, kinds, 0}; }
static inline Value no_value(void) { return borrowed("dl_nothing()", NOTHING); }
static inline Value never_there(void) { return borrowed("dl_nothing()", 0); }

/* ---- holding it */
Value fresh(Writer *w, Kinds kinds, const char *value);      /* a new name of the line's own, which has VALUE */
Value fixed_text(Writer *w, const char *text);
const char *owned(Writer *w, Value value, Kinds to);         /* the value, for what takes it over: a copy, unless the line can give it away */
void release(Writer *w, Value value);
void holds(Writer *w, const char *name);                     /* NAME has something now; */
const char *holding(Writer *w, const char *name);            /* the C that says so */
void gone(Writer *w, const char *name);                      /* another has it */

/* ---- names of the program */
Kinds variable_kinds(const Writer *w, int n);
void set_name(Writer *w, int n, Value value);                /* takes VALUE over */
const char *site(Writer *w);                                 /* where in the program the line is, for an error */

/* ---- C that goes inside other C */
typedef struct { Text out; Line *line; const Node *root; bool calls; } Aside;
Aside aside(Writer *w);                                      /* what is written from here on is a piece of its own, */
const char *back_from(Writer *w, Aside before);              /* which this gives */
#endif
