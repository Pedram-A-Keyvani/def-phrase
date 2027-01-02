/* What a phrase gives, or sets a name to, and what its word says holds of that. */
#include "through.h"

/* a list is itself, not what is in it: a name stands for it */
static bool has_list(const Node *node) {
    if (node->what == LIST_VALUE) return true;
    for (int i = 0; i < node->length; i++) if (has_list(node->at[i])) return true;
    return false;
}

/* ---- what it gives, as it is now
 * Another call may give another value, so it is a value of its own: what the word's lines say of what it gives is known of it. */
static bool says_it_of(const Word *line, Told told, const Word *word) {
    if (!told.said || at_the_end(told.when) || line->of_body || line->any_value || line->why_not) return false;
    return word != now.word || line->about_result; /* of itself, only what it gave */
}
static void know_given(const Node *call, const Node *value, Way *way) {
    Word *word = call->word;
    if (!word->proofs.length || !usable(word)) return;
    each(Word, line, promises(word)) {
        const Told told = told_by(line);
        if (!says_it_of(line, told, word)) continue;
        const Told of_it = told_of_what_it_gives(told, line, word, value);
        know(&way->facts, known_of(told_with(of_it, (const Node *const *)call->at, call->length)));
    }
}
const Node *given_once(const Node *node, Way *way) {
    if (!is_call(node) || gives_the_same(node)) return now_is(node, way);
    if (later_places(node->word)) return some_value("a value");
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at + 1);
    for (int p = 0; p < node->length; p++) made->at[p] = (Node *)given_once(node->at[p], way);
    if (gives_the_same(made)) return made;
    Node *value = (Node *)some_value("a value");
    value->made_by = made;
    know_given(made, value, way);
    return value;
}

/* ---- what it sets a name to: `name is VALUE`, or a word of that one line, `divisor goes up by 1` */
static bool sets_a_value(const Word *word) { return word->sets_name && word->set_from >= 0; }
static const Node *set_here(const Node *node, Way *way, int *name) {
    if (!sets_a_value(node->word) || node->at[node->naming - 1]->what != VARIABLE) return NULL;
    const Node *value = node->at[node->word->set_from];
    *name = named_by(node);
    if (value->what == LIST_VALUE) {
        Node *list = (Node *)some_value(name_written(here.scope, *name));
        list->made_by = value;
        return list;
    }
    return has_list(value) ? NULL : given_once(value, way);
}
static const Node *line_that_names(const Word *word) { /* the only one of a def with no names of its own, or NULL */
    if (word->does != TREE || !body_of((Word *)word)) return NULL;
    const Body *body = word->body;
    if (body->lines.length != 1 || body->scope.names.length != (size_t)word->takes) return NULL;
    const Statement *line = body->lines.at[0];
    bool names = !line->question && !line->block.length && line->node && is_call(line->node) && line->node->naming;
    return names ? line->node : NULL;
}
static bool stays_as_given(const Node *node) { return node->what != BLOCK && !has_list(node) && gives_the_same(node) && changes_nothing(node); }
static const Node *set_by_def(const Node *node, Way *way, int *name) {
    const Node *line = line_that_names(node->word);
    if (!line || !sets_a_value(line->word)) return NULL;
    const Node *named = line->at[line->naming - 1], *value = line->at[line->word->set_from];
    if (named->what == VARIABLE) named = node->at[named->variable];
    if (named->what != VARIABLE || !stays_as_given(value)) return NULL;
    *name = named->variable;
    const Node *given[9] = {0};
    for (int p = 0; p < node->length; p++) {
        if (!stays_as_given(node->at[p])) return NULL;
        given[p] = now_is(node->at[p], way);
    }
    return filled_in(value, given, node->word->takes);
}
const Node *sets_to(const Node *node, Way *way, int *name) { return node->naming ? set_here(node, way, name) : set_by_def(node, way, name); }

/* ---- what its word says holds once it ended, `QUESTION when it ends`, of what the names are then */
static bool is_answered_the_same(const Node *node, const Node *said) { /* a question that changes something may be answered another way right after */
    for (int p = 0; p < node->length; p++)
        if (node->at[p]->what != BLOCK && speaks_of(said, p) && !changes_nothing(node->at[p])) return false;
    return true;
}
void know_ended(const Node *node, Way *way) {
    Word *word = node->word;
    if (!word->proofs.length) return;
    each(Word, line, promises(word)) {
        const Told told = told_by(line);
        if (!told.said || !at_the_end(told.when) || line->why_not) continue;
        if (!usable(word) || !is_answered_the_same(node, told.said)) continue;
        const Node *places[9] = {0};
        for (int p = 0; p < node->length; p++) if (node->at[p]->what != BLOCK) places[p] = now_is(node->at[p], way);
        know(&way->facts, it_is(filled_in(told.said, places, 9)));
    }
}
