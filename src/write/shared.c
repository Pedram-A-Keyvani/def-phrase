/* Names that words share while the app runs: each is one C variable. */
#include "shared.h"
#include "values.h"

/* ---- those that a word's lines can set: a line that calls one holds what it reads */
static void lines_set(const Scope *scope, const List *lines);
static void node_sets_shared(const Scope *scope, const Node *node) {
    if (!node) return;
    int name = named_by(node);
    Global *global = name >= 0 ? global_of(scope, name) : NULL;
    if (global) global->set_by_words = true;
    for (int i = 0; i < node->length; i++) node_sets_shared(scope, node->at[i]);
    lines_set(scope, &node->block);
}
static void lines_set(const Scope *scope, const List *lines) {
    each(const Statement, line, lines) node_sets_shared(scope, line->node), lines_set(scope, &line->block);
}

/* ---- those with a `fixed` line: that line alone sets them, to a value nothing can change in place */
static void line_keeps_fixed(const Scope *scope, const Statement *line) {
    for (size_t n = 0; n < scope->names.length; n++) {
        const Global *global = global_of(scope, n);
        const Line *fixed = global ? global->fixed : NULL;
        if (!fixed || (line->line->number == fixed->number && line->line->source == fixed->source) || !node_sets(line->node, n)) continue;
        const char *path = global->home->path, *slash = strrchr(path, '/');
        fail(line->line, "`%s` is set once and for all, at line %d of %s: give this value another name", (char *)scope->names.at[n], fixed->number, slash ? slash + 1 : path);
    }
}
static void keep_fixed(const Scope *scope, const List *lines);
static void under_keeps_fixed(const Scope *scope, const Node *node) {
    if (!node) return;
    keep_fixed(scope, &node->block);
    for (int i = 0; i < node->length; i++) under_keeps_fixed(scope, node->at[i]);
}
static void keep_fixed(const Scope *scope, const List *lines) {
    each(const Statement, line, lines) { /* the lines under it first: the error is at the line itself */
        under_keeps_fixed(scope, line->node);
        keep_fixed(scope, &line->block);
        line_keeps_fixed(scope, line);
    }
}
static void fixed_has_no_parts(const Global *global) {
    if (!global->fixed || !(global->kinds & (LIST | TABLE))) return;
    fail(global->fixed, "`%s` is set once and for all, so it is a number, a text or a truth, and this can be a list or a table: what is in one can change", global->name);
}

void shared_known(const Types *types) {
    const Instance *program = types->instances.at[0];
    each(const Instance, one, &types->instances) if (one != program) lines_set(&one->body->scope, &one->body->lines);
    each(const Instance, one, &types->instances) keep_fixed(&one->body->scope, &one->body->lines);
    each(const Global, global, &types->program->globals) fixed_has_no_parts(global);
}

/* ---- their C */
void declare_shared(Text *out, const List *globals) {
    each(const Global, global, globals) {
        int n = global->number;
        if (is_plain(global->kinds)) add(out, "static %s g%d; static bool has_g%d;\n", held_as(global->kinds), n, n);
        else add(out, "static dl_value g%d;\n", n);
    }
}
void unset_shared(Text *out, const List *globals) {
    each(const Global, global, globals) if (!is_plain(global->kinds)) add(out, "g%d = dl_unset();\n", global->number);
}
void drop_shared(Text *out, const List *globals) {
    each(const Global, global, globals) if (!is_plain(global->kinds)) add(out, "dl_drop(g%d);\n", global->number);
}
