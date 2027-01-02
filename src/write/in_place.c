/* A word whose C is written where it is used, with its places filled in: one with a block or a later place, or that ends its word. Its C
 * is in cuts (cuts.c), and here is what each use puts there. A place that is worked out first is its value; a block is its lines; a
 * later place is worked out where the C uses it, as a truth or a value, or in GIVE(PLACE), as what the word gives. `where` is the place in the
 * program. */
#include "in_place.h"
#include "lines.h"
#include "tries.h"

typedef struct {
    Writer *w;
    Node *node;
    Word *word;
    const Version *version;
    Value *values;     /* of the places that are worked out first */
    Kinds result;
    Value out;         /* what the word gives */
    const char *where; /* made when the C names it */
    unsigned later, blocks, skipped; /* a bit for each such place; skipped: a known answer leaves it out */
    Text code;
} Use;
static bool is_block(const Use *use, int place) { return has_bit(use->blocks, place); }
static bool is_later(const Use *use, int place) { return has_bit(use->later, place); }
static bool is_skipped(const Use *use, int place) { return has_bit(use->skipped, place); }
static bool is_its_name(const Use *use, int place) { return place == use->word->sets_name - 1; }
static int name_set(const Use *use) { return use->word->sets_name ? use->node->at[use->word->sets_name - 1]->variable : -1; }

/* ---- before its C */
/* a step's place, and the word there gives a value: there is no use for it */
static void no_value_for_step(const Use *use, int n, Kinds given) {
    if (!is_later(use, n) || is_block(use, n) || given == NOTHING) return;
    each(const Version, version, &use->word->versions) if (!same_text(version->given[n], "nothing")) return;
    const Word *there = use->node->at[n]->word;
    fail(use->w->line, "`%s` gives a value here, and nothing takes it: only something that is done goes there", there ? phrase_text(there, 0) : "this");
}
static const Version *version_here(const Use *use) {
    const Word *word = use->word;
    Kinds given[8];
    for (int n = 0; n < word->takes; n++) {
        bool has_none = is_block(use, n) || is_skipped(use, n);
        given[n] = !is_later(use, n) ? use->values[n].kinds : has_none ? NOTHING : kinds_of(use->w->instance, use->node->at[n]);
    }
    int k = sure_version(word, given);
    if (k >= 0) return word->versions.at[k];
    for (int n = 0; n < word->takes; n++) no_value_for_step(use, n, given[n]);
    fail(use->w->line, "the compiler cannot tell which C of `%s` fits here: give it one for any `value`", phrase_text(word, 0));
}
/* where the word's value is kept, for a word that gives one */
static Value value_kept(const Use *use) {
    if (use->version->adds) return fresh(use->w, use->result, "dl_of_list(dl_list_new())");
    bool gives = use->version->gives_places;
    each(const Cut, cut, &use->version->cuts) gives |= cut->kind == GIVES;
    return gives ? fresh(use->w, use->result, empty_of(use->result)) : no_value();
}
/* a value the C uses after a block is kept: the block may set the name it came from */
static void keep_past_blocks(Use *use) {
    bool block_before = false;
    each(const Cut, cut, &use->version->cuts) {
        int n = cut->kind == SETS_NAME ? cut->from : cut->kind == A_PLACE ? cut->place : -1;
        if (n < 0) continue;
        if (is_block(use, n)) { block_before = true; continue; }
        Value *value = &use->values[n];
        if (!block_before || is_later(use, n) || is_its_name(use, n) || is_plain(value->kinds) || value->owned) continue;
        *value = (Value){owned(use->w, *value, value->kinds), true, value->kinds, 0};
        holds(use->w, value->name);
    }
}

/* ---- a later place: C that works it out where it stands */
static const char *as_expression(Writer *w, Aside before, const char *name) { return form("({\n%s%s; })", back_from(w, before), name); }
static const char *later_truth(Writer *w, Node *node) {
    const Aside before = aside(w);
    const Value value = value_of(w, node);
    const char *name = form("l%d", w->next++);
    add(&w->out, "bool %s = %s;\n", name, truth_of(value));
    release(w, value);
    return as_expression(w, before, name);
}
static const char *later_value(Writer *w, Node *node, Kinds kinds) {
    const Aside before = aside(w);
    const Value value = value_of(w, node);
    const char *name = form("l%d", w->next++), *mine = owned(w, value, kinds);
    add(&w->out, "%s %s = %s;\n", held_as(kinds), name, mine);
    return as_expression(w, before, name);
}

/* ---- each cut */
static void fill_site(Use *use) {
    if (!use->where) use->where = site(use->w);
    add(&use->code, "%s", use->where);
}
static void fill_gives(Use *use, const Cut *cut) {
    if (cut->place < 0) { add(&use->code, "%s = ", use->out.name); return; } /* the C after it works the value out */
    if (is_skipped(use, cut->place)) { add(&use->code, "(void)0"); return; }
    const char *value = later_value(use->w, use->node->at[cut->place], use->result);
    const char *now = is_plain(use->result) ? "" : holding(use->w, use->out.name);
    add(&use->code, *now ? "({ %s = %s; %s})" : "%s = %s", use->out.name, value, now);
}
static void fill_adds(Use *use, const Cut *cut) {
    add(&use->code, "dl_list_add(%s.as.list, dl_kept(%s))", use->out.name, later_value(use->w, use->node->at[cut->place], ANY));
}

/* C that leaves the word: what its loops hold is let go of */
void leave_word(Writer *w) {
    for (size_t i = w->open.length; i-- > 0;) {
        const char *name = w->open.at[i];
        gone(w, name);
        add(&w->out, "dl_drop(%s);\n", name);
    }
    add(&w->out, "%sgoto end;\n", w->apart ? "*(bool *)names[0] = true;\n" : "");
    w->ends = true;
}
/* the value of NODE is what the word gives, and then it ends; one that says nothing leaves it what it has */
static void set_result(Writer *w, Node *node) {
    const Value value = value_of(w, node);
    Kinds result = w->instance->result;
    if (!value.kinds) return;
    if (value.kinds == NOTHING) { release(w, value); return; }
    if (is_plain(result)) { add(&w->out, "result = %s;\n", as_kinds(value, result)); return; }
    const char *mine = owned(w, value, ANY);
    add(&w->out, "dl_drop(result);\nresult = %s;\n", mine);
}
static void fill_ends(Use *use, const Cut *cut) {
    if (cut->place >= 0 && is_skipped(use, cut->place)) { add(&use->code, "(void)0"); return; }
    const Aside before = aside(use->w);
    if (cut->place >= 0) set_result(use->w, use->node->at[cut->place]); /* END(): nothing to give */
    leave_word(use->w);
    add(&use->code, "{\n%s}", back_from(use->w, before));
}

/* SET(NAME, VALUE) and SETS(NAME) */
static void sure_of_its_name(const Use *use, const char *verb) {
    const Node *node = use->node;
    if (node->naming == use->word->sets_name) return;
    fail(use->version->line, "%s takes the place that has its name: %s(%s)", verb, verb, node->naming ? use->word->names[node->naming - 1] : "NAME");
}
/* a place's value, which the name takes over: a list or a table is copied for its new name */
static void set_from_place(Use *use, int name, Value *from) {
    Kinds to = variable_kinds(use->w, name);
    const char *new = owned(use->w, *from, to);
    bool whole = is_plain(to) || never_shared(from->kinds);
    set_name(use->w, name, (Value){whole ? new : form("dl_kept(%s)", new), true, to, 0});
    from->owned = false;
}
static void set_from_c(Use *use, int name, const Cut *cut) {
    bool whole_number = same_text(use->version->given[cut->place], "int");
    set_name(use->w, name, (Value){cut->text, !whole_number, whole_number ? INT : ANY, 0});
}
static void fill_sets_name(Use *use, const Cut *cut) {
    sure_of_its_name(use, "SET");
    const Aside before = aside(use->w);
    if (cut->from >= 0) set_from_place(use, name_set(use), &use->values[cut->from]);
    else set_from_c(use, name_set(use), cut);
    add(&use->code, "{\n%s}", back_from(use->w, before));
}
static void fill_is_set(Use *use) {
    sure_of_its_name(use, "SETS");
    bool by_a_block = false;
    for (int n = 0; n < use->word->takes; n++)
        if (is_block(use, n) && !is_skipped(use, n)) by_a_block |= sets(&use->node->at[n]->block, name_set(use));
    add(&use->code, "%d", by_a_block);
}

/* a place by its name */
static const char *name_now(const Use *use, int place) { /* the name the word sets, as it is now */
    int name = name_set(use);
    const Value now = borrowed(form("v%d", name), variable_kinds(use->w, name));
    return as_kinds(now, same_text(use->version->given[place], "int") ? INT : ANY);
}
static const char *block_at(const Use *use, int place) {
    Writer *w = use->w;
    const Aside before = aside(w);
    size_t open = w->open.length; /* an END inside drops what the word holds */
    for (int n = 0; n < use->word->takes; n++) {
        const Value value = use->values[n];
        if (!is_later(use, n) && value.owned && !is_plain(value.kinds)) push(&w->open, (void *)value.name);
    }
    int name = name_set(use);
    bool was_sure = name >= 0 && w->sure[name];
    if (name >= 0 && has_bit(use->version->set_before, place)) w->sure[name] = true;
    write_lines(w, &use->node->at[place]->block, 0);
    if (name >= 0) w->sure[name] = was_sure;
    w->open.length = open;
    return form("{\n%s}", back_from(w, before));
}
static const char *step_at(const Use *use, int place) {
    const Aside before = aside(use->w);
    release(use->w, value_of(use->w, use->node->at[place]));
    return form("{\n%s}", back_from(use->w, before));
}
static const char *place_at(const Use *use, int n) {
    const char *given = use->version->given[n]; /* of a block: NULL */
    bool question = given && same_text(given, "bool");
    if (is_its_name(use, n)) return name_now(use, n);
    if (is_skipped(use, n)) return is_block(use, n) ? "{}" : question ? "false" : "(void)0"; /* never reached */
    if (is_block(use, n)) return block_at(use, n);
    if (!is_later(use, n)) return question ? truth_of(use->values[n]) : as_given(use->values[n], takes(given)); /* any value is true or false */
    if (same_text(given, "nothing")) return step_at(use, n);
    return question ? later_truth(use->w, use->node->at[n]) : later_value(use->w, use->node->at[n], takes(given));
}
static void fill(Use *use, const Cut *cut) {
    switch (cut->kind) {
    case AS_IT_IS: add(&use->code, "%s", cut->text); return;
    case A_SITE: fill_site(use); return;
    case A_PLACE: add(&use->code, "%s", place_at(use, cut->place)); return;
    case GIVES: fill_gives(use, cut); return;
    case ADDS: fill_adds(use, cut); return;
    case TRIES: add(&use->code, "%s", try_run(use->w, use->node->at[cut->place])); return;
    case ENDS: fill_ends(use, cut); return;
    case SETS_NAME: fill_sets_name(use, cut); return;
    case IS_SET: fill_is_set(use); return;
    }
}

Value write_in_place(Writer *w, Node *node, Value *values, Kinds result) {
    Word *word = node->word;
    Use use = {.w = w, .node = node, .word = word, .values = values, .result = result,
               .later = later_places(word), .blocks = block_places(word), .skipped = unchosen_places(w->instance, node)};
    use.version = version_here(&use);
    use.out = value_kept(&use);
    keep_past_blocks(&use);
    each(const Cut, cut, &use.version->cuts) fill(&use, cut);
    add(&w->out, "%s\n", use.code.at ? use.code.at : "");
    return use.out;
}
