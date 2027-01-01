/* Whether a phrase gives the same each time it is asked of the same, and changes nothing. Only what does can be reasoned of: another
 * may answer one thing now, and another right after. */
#include <stdint.h>
#include "../tree.h"

/* ---- gives the same: it uses nothing outside, and no shared name */
enum { MOST_STEPS = 2000, DEEPEST = 6 }; /* further in, it is taken not to */
static int steps_left;
static const Word *inside[DEEPEST + 2]; /* the words that are being looked into */
static bool word_gives_the_same(const Word *word, int depth);
static bool lines_give_the_same(const List *lines, int depth);
static bool node_gives_the_same(const Node *node, int depth) {
    if (!node) return true;
    if (--steps_left < 0 || (is_call(node) && !word_gives_the_same(node->word, depth))) return false;
    for (int i = 0; i < node->length; i++) if (!node_gives_the_same(node->at[i], depth)) return false;
    return lines_give_the_same(&node->block, depth);
}
static bool lines_give_the_same(const List *lines, int depth) {
    each(const Statement, line, lines) if (!node_gives_the_same(line->node, depth) || !lines_give_the_same(&line->block, depth)) return false;
    return true;
}
static bool has_shared_name(const Scope *scope) {
    for (size_t n = 0; n < scope->names.length; n++) if (global_of(scope, n)) return true;
    return false;
}
static bool word_gives_the_same(const Word *word, int depth) {
    if (word->outside) return false;
    if (word->does == CCODE) return true;
    if (depth > DEEPEST || !body_of((Word *)word) || has_shared_name(&word->body->scope)) return false;
    for (int i = 0; i <= depth; i++) if (inside[i] == word) return true; /* a word that calls itself does as its other lines do */
    inside[depth] = word;
    bool same = lines_give_the_same(&word->body->lines, depth + 1);
    inside[depth] = NULL;
    return same;
}
bool gives_the_same(const Node *node) {
    steps_left = MOST_STEPS;
    return node_gives_the_same(node, 0);
}

/* ---- changes nothing: no list or table that was there before it
 * A word in C says what it changes (`LIST is changed`), and a def is looked into: a list that a name of its own was set to is its own. */
enum { SOMETHING = 1 << 8 }; /* what no place of the word is */
static List looked_into;     /* of Word: those of the search that goes on */
static bool learned;         /* one of them changes more than was known */
static unsigned changed_by_lines(const List *lines, const Body *in);

/* a line sets NAME to what is in a list, and not to a copy: `for each NAME in LIST` */
static bool loops_with(const List *lines, int name);
static bool node_loops_with(const Node *node, int name) {
    if (!node) return false;
    if (named_by(node) == name && !(node->word->sets_name && node->word->set_from >= 0)) return true;
    for (int i = 0; i < node->length; i++) if (node_loops_with(node->at[i], name)) return true;
    return loops_with(&node->block, name);
}
static bool loops_with(const List *lines, int name) {
    each(const Statement, line, lines) if (node_loops_with(line->node, name) || loops_with(&line->block, name)) return true;
    return false;
}

static unsigned changed_by(Word *word) { /* a bit for each place whose list it changes */
    if (word->does == CCODE) return places_named(word, &word->changed);
    if (!body_of(word)) return SOMETHING;
    if (word->changes_known || has_item(&looked_into, word)) return word->changes; /* so far */
    push(&looked_into, word);
    unsigned all = word->changes | changed_by_lines(&word->body->lines, word->body);
    learned |= all != word->changes;
    return word->changes = all;
}
static unsigned owner_of_name(int name, const Body *in) {
    if (!in || global_of(&in->scope, name) || loops_with(&in->lines, name)) return SOMETHING;
    return name < in->scope.parameters ? 1u << name : 0;
}
static unsigned owners(const Node *node, const Body *in) { /* whose the list NODE is part of, IN the body of a word */
    if (node->what == VARIABLE) return owner_of_name(node->variable, in);
    unsigned all = 0;
    for (int i = 0; i < node->length; i++) all |= owners(node->at[i], in);
    return all;
}
static bool sets_its_name(const Node *call) { /* `for each n in LIST` changes LIST where its lines set n */
    for (int p = 0; p < call->length; p++) if (sets(&call->at[p]->block, named_by(call))) return true;
    return false;
}
static unsigned changed_by_call(const Node *call, const Body *in) {
    unsigned changed = changed_by(call->word), all = changed & SOMETHING;
    if (call->word->does == CCODE && call->naming && !sets_its_name(call)) return 0;
    for (int p = 0; p < call->length; p++) if (has_bit(changed, p)) all |= owners(call->at[p], in);
    return all;
}
static unsigned changed_by_node(const Node *node, const Body *in) {
    if (!node) return 0;
    unsigned all = changed_by_lines(&node->block, in);
    for (int i = 0; i < node->length; i++) all |= changed_by_node(node->at[i], in);
    return is_call(node) ? all | changed_by_call(node, in) : all;
}
static unsigned changed_by_lines(const List *lines, const Body *in) {
    unsigned all = 0;
    each(const Statement, line, lines) all |= changed_by_node(line->node, in) | changed_by_lines(&line->block, in);
    return all;
}
bool changes_nothing(const Node *node) {
    unsigned all;
    do { /* words may call each other: again, until nothing more is learned */
        looked_into = (List){0}, learned = false;
        all = changed_by_node(node, NULL);
    } while (learned);
    each(Word, word, &looked_into) word->changes_known = true;
    return !all;
}

/* ---- both: worked out once for each word */
static bool is_steady(const Word *word) {
    steps_left = MOST_STEPS;
    return !word->changed.length && word_gives_the_same(word, 0) && changes_nothing(call_of((Word *)word));
}
bool steady(const Word *word) {
    static struct { const Word *word; const Body *body; bool is; } known[4096];
    size_t at = ((uintptr_t)word >> 4) % 4096;
    if (known[at].word != word || known[at].body != word->body) {
        bool is = is_steady(word); /* it may read the body */
        known[at].word = word, known[at].body = word->body, known[at].is = is;
    }
    return known[at].is;
}
