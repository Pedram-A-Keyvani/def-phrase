/* Questions that are answered while compiling: `PLACE is a whole number`, when the kinds of the place say so. Only those made of
 * questions about names and written values are: they do nothing but answer, so leaving them out of the app changes nothing. */
#include "../tree.h"

static bool is_plain(const Node *node) { return node->what == VARIABLE || node->what == INTEGER || node->what == REAL || node->what == STRING_VALUE; }
static Answer answer_of_kind(const Instance *instance, const Node *about, Kinds asks) {
    if (!is_plain(about)) return NOT_ASKED;
    Kinds kinds = BASE(instance->nodes[about->id - instance->body->first]);
    if (!kinds) return NOT_YET;
    return !(kinds & ~asks) ? YES : !(kinds & asks) ? NO : AT_RUN;
}
/* of `A and B`, where a no settles it, or `A or B`, where a yes does */
static Answer answer_of_two(Answer a, Answer b, Answer settles) {
    if (a == NOT_ASKED || b == NOT_ASKED) return NOT_ASKED;
    if (a == settles || b == settles) return settles;
    if (a == NOT_YET || b == NOT_YET) return NOT_YET;
    return a == AT_RUN || b == AT_RUN ? AT_RUN : a;
}
Answer answered(const Instance *instance, const Node *node) {
    if (!is_call(node) || node->word->answers == ASKS_NOTHING) return NOT_ASKED;
    const Word *word = node->word;
    if (word->answers == ASKS_KIND) return answer_of_kind(instance, node->at[0], word->asks);
    Answer first = answered(instance, node->at[0]);
    if (word->answers == ASKS_NOT) return first == YES ? NO : first == NO ? YES : first;
    return answer_of_two(first, answered(instance, node->at[1]), word->answers == ASKS_AND ? NO : YES);
}

/* ---- what an answer leaves out: yes keeps only the first later place, no only the second */
unsigned unchosen_places(const Instance *instance, const Node *node) {
    int decides = decides_place(node->word);
    if (decides < 0) return 0;
    Answer answer = answered(instance, node->at[decides]);
    if (answer == AT_RUN || answer == NOT_ASKED) return 0;
    unsigned later = later_places(node->word), first = later & -later, others = later & ~first;
    return answer == YES ? others : answer == NO ? later & ~(others & -others) : later;
}
/* whether NODE surely ends its body: `finish`, or a word that ends when its question holds, or one whose answer is known and keeps a
 * place that surely ends (`finish with 1 when PLACE is a whole number`, given a whole number) */
bool surely_ends(const Instance *instance, const Node *node) {
    if (!node || !is_call(node)) return false;
    int decides = decides_place(node->word);
    if (decides >= 0 && answered(instance, node->at[decides]) != YES) return false; /* it may not end, or a no keeps its lines apart */
    if (node->word->ends) return true;
    unsigned later = decides < 0 ? 0 : later_places(node->word);
    return later && surely_ends(instance, node->at[__builtin_ctz(later)]); /* the place a yes keeps */
}
/* what a question asks about, when it is the line before it */
Node *line_before(const Statement *line) {
    const Node *node = line->question ? line->node : NULL;
    if (!node || !is_call(node) || !node->length || !node->at[0] || node->at[0]->what != BLOCK) return NULL;
    return has_bit(later_places(node->word) & ~block_places(node->word), 0) ? node->at[0] : NULL;
}
