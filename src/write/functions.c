/* A word of lines as a function of C, and the program's own lines as one. */
#include "functions.h"
#include "calls.h"
#include "lines.h"
#include "shared.h"
#include "tries.h"
#include "values.h"

/* ---- its names, `v0`, `v1`, ... */
static void declare_name(Writer *w, int n) {
    const Global *global = global_of(scope_of(w), n);
    Kinds kinds = variable_kinds(w, n);
    if (global) add(&w->out, "#define v%d g%d\n#define has%d has_g%d\n", n, global->number, n, global->number); /* it is the shared one */
    else if (is_plain(kinds)) add(&w->out, "%s v%d = 0; bool has%d = false;\n", held_as(kinds), n, n);
    else if (w->frame.careful) add(&w->out, "#define v%d held[%zu]\n", n, w->frame.held++);
    else add(&w->out, "dl_value v%d = dl_unset();\n", n);
}
static void drop_name(Writer *w, int n) {
    if (!global_of(scope_of(w), n) && !is_plain(variable_kinds(w, n))) add(&w->out, "dl_drop(v%d);\n", n);
}
static void undefine_name(Writer *w, int n) {
    if (global_of(scope_of(w), n)) add(&w->out, "#undef v%d\n#undef has%d\n", n, n);
    else if (w->frame.careful && !is_plain(variable_kinds(w, n))) add(&w->out, "#undef v%d\n", n);
}
static void declare_names(Writer *w) { for (int n = scope_of(w)->parameters; n < (int)scope_of(w)->names.length; n++) declare_name(w, n); }
static void drop_names(Writer *w) { for (int n = scope_of(w)->parameters; n < (int)scope_of(w)->names.length; n++) drop_name(w, n); }
static void undefine_names(Writer *w) { for (int n = scope_of(w)->parameters; n < (int)scope_of(w)->names.length; n++) undefine_name(w, n); }

static void start_on(Writer *w, Instance *instance) {
    w->instance = instance;
    w->next = 0;
    w->ends = false;
    w->sure = take(instance->body->scope.names.length + 1);
    w->frame.slots = (List){0}, w->frame.held = 0;
}

/* ---- a word */
/* only a place that `is changed` is set, and it is */
static void places_checked(const Instance *instance) {
    const Word *word = instance->word;
    const List *lines = &instance->body->lines;
    unsigned changed = changed_places(word);
    each(const Statement, line, lines) {
        for (int n = 0; n < word->takes; n++) {
            if (has_bit(changed, n) || (!node_sets(line->node, n) && !sets((List *)&line->block, n))) continue;
            fail(line->line, "a word cannot set what it was given: %s. To set the name it is given, write `%s is changed` over the body, further in than it", word->names[n], word->names[n]);
        }
    }
    for (int n = 0; n < word->takes; n++)
        if (has_bit(changed, n) && !sets((List *)lines, n)) fail(word->line, "%s is changed, but nothing sets it", word->names[n]);
}
const char *signature(Writer *w, const Instance *instance) {
    Word *word = instance->word;
    Text takes = {0};
    add(&takes, "%s", is_handed(w, instance) ? "const dl_site *where" : "");
    for (int n = 0; n < word->takes; n++) {
        bool changed = has_bit(changed_places(word), n); /* it gets where the caller's name is */
        add(&takes, "%s%s %s%d", takes.length ? ", " : "", held_as(changed ? instance->variables[n] : instance->given[n]), changed ? "*p" : "v", n);
    }
    const char *alone = thin(w->program, word) ? "inline " : ""; /* it calls no def-phrase word: it is small and cannot recurse, and the caller takes it in */
    return form("static %s%s f%d%s(%s)", alone, held_as(instance->result), instance->number, w->frame.careful ? "c" : "", takes.length ? takes.at : "void");
}
/* what it gives, in `result`: under a TRY it is the first thing in the frame */
static bool result_in_frame(const Writer *w, Kinds result) { return w->frame.careful && !is_plain(result); }
static void declare_result(Writer *w, Kinds result) {
    if (result_in_frame(w, result)) add(&w->out, "#define result held[%zu]\nresult = dl_nothing();\n", w->frame.held++);
    else add(&w->out, "%s result = %s;\n", held_as(result), empty_of(result));
}
static const char *function_body(Writer *w, const Instance *instance, Kinds result) {
    const Text before = w->out;
    w->out = (Text){0};
    declare_result(w, result);
    for (int n = 0; n < instance->word->takes; n++) /* the caller's name, read and set where it is */
        if (has_bit(changed_places(instance->word), n)) add(&w->out, "#define v%d (*p%d)\nbool has%d = true; (void)has%d;\n", n, n, n, n);
    declare_names(w);
    write_lines(w, &instance->body->lines, result);
    if (w->ends) add(&w->out, "end:;\n");
    drop_names(w);
    const char *body = framed(w, w->out.at);
    w->out = before;
    return body;
}
void write_function(Writer *w, Instance *instance) {
    Kinds result = instance->result ? instance->result : NOTHING;
    places_checked(instance);
    start_on(w, instance);
    w->handed = is_handed(w, instance);
    const char *body = function_body(w, instance, result);
    add(&w->out, "%s {\n%sreturn result;\n}\n", signature(w, instance), body);
    if (result_in_frame(w, result)) add(&w->out, "#undef result\n");
    for (int n = 0; n < instance->word->takes; n++) if (has_bit(changed_places(instance->word), n)) add(&w->out, "#undef v%d\n", n);
    undefine_names(w);
    w->handed = false;
}

/* ---- the program's own lines: what each gives is said */
void write_program(Writer *w) {
    const List *shared = &w->program->globals;
    start_on(w, w->types->instances.at[0]);
    add(&w->out, "static void program(void) {\n");
    unset_shared(&w->out, shared);
    declare_names(w);
    each(Statement, line, &w->instance->body->lines) {
        List alone = {0};
        push(&alone, line);
        add(&w->out, "{\ndl_value result = dl_nothing();\n");
        write_lines(w, &alone, ANY);
        surely_set(w, line); /* they run one after another, as a block's do */
        add(&w->out, "dl_result(result);\ndl_drop(result);\n}\n");
    }
    drop_names(w);
    drop_shared(&w->out, shared);
    undefine_names(w);
    add(&w->out, "}\n");
}
