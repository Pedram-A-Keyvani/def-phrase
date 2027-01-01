/* TRY: what may go wrong runs in a function of its own, `try3`, which an error comes back from. That function gets where each name it
 * reads or sets is, so what it changed stays changed. */
#include "tries.h"
#include "in_place.h"
#include "lines.h"
#include "names.h"

const char *framed(const Writer *w, const char *body) {
    size_t held = w->frame.held;
    if (!held) return body;
    return form("dl_value held[%zu];\nmemset(held, 0, sizeof held);\ndl_frame frame = {dl_frames, %zu, held};\ndl_frames = &frame;\n%sdl_frames = frame.outer;\n", held, held, body);
}

/* ---- the names */
typedef struct {
    Text given;       /* where each is, for the call */
    Text open, shut;  /* what makes them those names in the function, and no longer after it */
    int count;
} Names;
static void give(Names *names, const char *where) { add(&names->given, "%s%s", names->count++ ? ", " : "", where); }

static void give_name(Writer *w, Names *names, int n) {
    const Global *global = global_of(scope_of(w), n);
    if (global) { /* the shared one, there as here */
        int g = global->number;
        add(&names->open, "#define v%d g%d\n#define has%d has_g%d\n", n, g, n, g);
        add(&names->shut, "#undef v%d\n#undef has%d\n", n, n);
        return;
    }
    Kinds kinds = variable_kinds(w, n);
    add(&names->open, "#define v%d (*(%s *)names[%d])\n", n, held_as(kinds), names->count);
    add(&names->shut, "#undef v%d\n", n);
    give(names, form("(void *)&v%d", n));
    if (!is_plain(kinds) || n < scope_of(w)->parameters) return;
    add(&names->open, "#define has%d (*(bool *)names[%d])\n", n, names->count);
    add(&names->shut, "#undef has%d\n", n);
    give(names, form("(void *)&has%d", n));
}
static void give_names(Writer *w, Names *names, const Node *node) {
    for (size_t n = 0; n < scope_of(w)->names.length; n++) if (in_node(node, n)) give_name(w, names, n);
}

/* ---- the function */
/* what NODE does, as the body of a function, with a frame of its own; whether it may end the word goes in ENDS */
static const char *body_apart(Writer *w, Node *node, bool *ends) {
    const Writer here = *w;
    const Aside before = aside(w);
    w->frame = (Frame){.careful = true};
    if (node->what == BLOCK) {
        w->apart = true, w->ends = false, w->open = (List){0};
        write_lines(w, &node->block, w->gives);
        if (w->ends) add(&w->out, "end:;\n");
        *ends = w->ends;
    } else release(w, value_of(w, node));
    const char *body = framed(w, back_from(w, before));
    w->frame = here.frame, w->apart = here.apart, w->ends = here.ends, w->open = here.open;
    return body;
}
static void add_function(Writer *w, int number, const Names *names, const char *body) {
    add(&w->trying, "static void try%d(const dl_site *, void **, void *);\n", number);
    if (names->open.length) add(&w->tries, "%s", names->open.at);
    add(&w->tries, "static void try%d(const dl_site *where, void **names, void *out) {\n%s}\n", number, body);
    if (names->shut.length) add(&w->tries, "%s", names->shut.at);
}
static const char *run_of(const Writer *w, int number, const Names *names, const char *out) {
    return form("dl_tried(try%d, %s, (void *[]){%s}, %s)", number, w->handed ? "where" : "0", names->count ? names->given.at : "0", out);
}

static const char *try_value(Writer *w, Node *node) {
    int number = w->trials++;
    Names names = {0};
    give_names(w, &names, node);
    add_function(w, number, &names, body_apart(w, node, NULL));
    return run_of(w, number, &names, "0");
}
/* a line before: what it gives, and its `finish`, are the body's */
static const char *try_lines(Writer *w, Node *node) {
    int number = w->trials++;
    Kinds result = w->instance->result ? w->instance->result : NOTHING;
    const char *ended = form("ended%d", number);
    Names names = {0};
    give(&names, form("&%s", ended));
    add(&names.open, "#define result (*(%s *)out)\n", held_as(result));
    add(&names.shut, "#undef result\n");
    give_names(w, &names, node);

    bool ends;
    add_function(w, number, &names, body_apart(w, node, &ends));
    const char *run = run_of(w, number, &names, "&result");
    if (!ends) return form("({ bool %s = false; %s; })", ended, run);
    const Aside before = aside(w);
    leave_word(w);
    return form("({ bool %s = false, went = %s; if (%s) {\n%s} went; })", ended, run, ended, back_from(w, before));
}
const char *try_run(Writer *w, Node *node) { return node->what == BLOCK ? try_lines(w, node) : try_value(w, node); }
