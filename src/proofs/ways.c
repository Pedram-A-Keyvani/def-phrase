/* A way through lines, and what is known on it: a question that held, or did not, and what the words say holds of what they gave.
 * Nothing known is ever taken back. A name that is set again stands for another value, and what was known is still so of the old. */
#include "ways.h"

Now now;
Place here;

/* ---- values */
enum { FIRST_FRESH = 100 }; /* after the places of any word */
const Node *some_value(const char *name) {
    Node *made = take(sizeof *made);
    *made = (Node){.what = VARIABLE, .variable = FIRST_FRESH + now.fresh++, .text = name};
    return made;
}
const Node *stands_for(Way *way, int name) {
    if (!way->names[name]) forget(way, name);
    return way->names[name];
}
static const Node *value_of_name(const Node *node, Way *way) {
    const Global *global = global_of(here.scope, node->variable);
    bool any_word_may_set_it = global && !global->fixed;
    return any_word_may_set_it ? some_value(node->text) : stands_for(way, node->variable);
}
const Node *now_is(const Node *node, Way *way) {
    if (node->what == VARIABLE) return value_of_name(node, way);
    if (node->what == BLOCK || !node->length) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)now_is(node->at[i], way);
    return made;
}

/* ---- what is known */
static List with_fact(const List *facts, Known fact) {
    List all = {0};
    each(Known, known, facts) push(&all, known);
    know(&all, fact);
    return all;
}
bool shown_here(Known goal, const List *facts) { return shown(now.program, now.word, goal, facts); }
bool told_is_shown(Told told, const List *facts) {
    if (!told.when) return shown_here(it_is(told.said), facts);
    const List all = with_fact(facts, it_is(told.when));
    return shown_here(it_is(told.said), &all);
}
void know_needs(List *facts, Word *word) {
    each(Word, need, needs_asked(word)) {
        const Told told = told_by(need);
        if (told.said) know(facts, known_of(told));
    }
}

/* ---- another way: what is known up to here, and then something else */
Way *another(const Way *way) {
    Way *made = take(sizeof *made);
    size_t size = here.scope->names.length * sizeof *way->names;
    *made = *way, made->facts = (List){0}, made->names = take(size + 1);
    if (size) memcpy(made->names, way->names, size);
    each(Known, fact, &way->facts) push(&made->facts, fact);
    return made;
}
static bool all_know(const List *ways, const Known *fact) {
    each(const Way, way, ways) if (!has_item(&way->facts, fact)) return false;
    return true;
}
static bool all_have(const List *ways, size_t name, const Node *value) {
    each(const Way, way, ways) if (way->names[name] != value) return false;
    return true;
}
Way *as_one(const List *ways) {
    const Way *first = ways->at[0];
    Way *one = another(first);
    one->facts = (List){0}, one->unclear = true;
    each(Known, fact, &first->facts) if (all_know(ways, fact)) push(&one->facts, fact);
    for (size_t n = 0; n < here.scope->names.length; n++) if (!all_have(ways, n, first->names[n])) forget(one, n);
    return one;
}

/* ---- names that no longer stand for what they did */
void forget(Way *way, int name) { way->names[name] = some_value(name_written(here.scope, name)); }
static void forget_lines(Way *way, const List *lines) {
    each(const Statement, line, lines) forget_set(way, line->node), forget_lines(way, &line->block);
}
static void forget_set_by(Way *way, const Node *call) {
    unsigned changed = changed_places(call->word);
    for (int p = 0; p < call->length; p++) {
        bool sets = p == call->naming - 1 || has_bit(changed, p);
        if (sets && call->at[p]->what == VARIABLE) forget(way, call->at[p]->variable);
    }
}
void forget_set(Way *way, const Node *node) {
    if (!node) return;
    if (is_call(node)) forget_set_by(way, node);
    for (int i = 0; i < node->length; i++) forget_set(way, node->at[i]);
    forget_lines(way, &node->block);
}
/* a number, a yes or no, or a text is itself: only what has parts can change under its name */
void may_change(Way *way, const Node *node) {
    if (changes_nothing(node)) return;
    for (size_t n = 0; n < here.scope->names.length; n++) {
        bool has_parts = !here.kinds[n] || here.kinds[n] & ~(NOTHING | BOOL | INT | FLOAT | TEXT);
        if (has_parts) forget(way, n);
    }
}
