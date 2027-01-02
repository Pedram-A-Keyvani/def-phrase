/* What each phrase of a line needs is shown where it is used. What is not is asked as the app runs (`shown` and `unshown` of the
 * node), and told by `def-phrase proofs`. */
#include "through.h"

static bool is_told(const Unshown *one) {
    each(const Unshown, other, &now.of->unshown) if (other->line == one->line && same(other->said, one->said)) return true;
    return false;
}
static void tell_unshown(const Node *call, Known need) {
    Unshown *one = take(sizeof *one);
    *one = (Unshown){here.line, form("`%s` needs `%s`, and nothing before it shows that", spelled(call), spelled_known(need))};
    if (!is_told(one)) push(&now.of->unshown, one);
}
static void show_needs(Node *node, Way *way) {
    Word *word = node->word;
    if (!word->needs.length) return;
    const Node *call = now_is(node, way);
    const List *needs = needs_asked(word);
    for (size_t i = 0; i < needs->length; i++) {
        Told need = told_by(needs->at[i]);
        if (!need.said) continue;
        need = told_with(need, (const Node *const *)call->at, word->takes);
        bool is_shown = told_is_shown(need, &way->facts);
        *(is_shown ? &node->shown : &node->unshown) |= 1u << i;
        if (!is_shown) tell_unshown(call, it_is(need.said));
    }
}

/* ---- of the phrases in a node, those inside first
 * A later place is worked out only on an answer of the question that decides: the first on a yes, the second on a no. */
static void know_of_its_name(const Node *node, Way *way) { /* what the word says of the name it sets, in what is worked out with it */
    Word *word = node->word;
    if (!node->naming || !word->proofs.length) return;
    each(Word, line, promises(word)) {
        const Told told = told_by(line);
        if (!told.said || at_the_end(told.when) || !speaks_of(told.said, node->naming - 1) || line->why_not) continue;
        const Node *places[9] = {0};
        for (int p = 0; p < node->length; p++) if (node->at[p]->what != BLOCK) places[p] = now_is(node->at[p], way);
        know(&way->facts, known_of(told_with(told, places, word->takes)));
    }
}
static void needs_of_later(const Node *node, unsigned later, Way *way) {
    int decides = decides_place(node->word), nth = 0;
    for (int p = 0; p < node->length; p++) {
        if (!has_bit(later, p) || node->at[p]->what == BLOCK) continue;
        Way *there = another(way);
        know_of_its_name(node, there);
        if (decides >= 0 && nth < 2) know(&there->facts, plain_known(now_is(node->at[decides], way), nth == 0));
        nth++;
        if (!has_bit(node->word->tries, p)) needs_of(node->at[p], there); /* in what is only tried, they are asked as the app runs */
    }
}
static void needs_of_call(Node *node, Way *way) {
    unsigned later = later_places(node->word);
    for (int p = 0; p < node->length; p++) if (!has_bit(later, p)) needs_of(node->at[p], way);
    if (node->naming && later) forget_set(way, node);
    if (later) needs_of_later(node, later, way);
    show_needs(node, way);
}
void needs_of(const Node *node, Way *way) {
    if (node->what == BLOCK || !here.asks) return;
    if (is_call(node)) needs_of_call((Node *)node, way);
    else for (int i = 0; i < node->length; i++) needs_of(node->at[i], way);
}
