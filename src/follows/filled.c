/* Lines as questions: what one says, and values put in its places. */
#include "../tree.h"

/* ---- a tree, with others in its places */
const Node *filled_in(const Node *node, const Node *const *places, int takes) {
    if (node->what == VARIABLE) return node->variable < takes && places[node->variable] ? places[node->variable] : node;
    if (!node->length || node->what == BLOCK) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)filled_in(node->at[i], places, takes);
    return made;
}
static Node *place_of(const Word *word, int n) {
    Node *place = take(sizeof *place);
    *place = (Node){.what = VARIABLE, .variable = n, .text = word->names[n]};
    return place;
}
const Node *call_of(Word *word) { /* with its own places in them */
    Node *call = take(sizeof *call);
    *call = (Node){.what = CALL, .word = word, .length = word->takes, .at = take((word->takes + 1) * sizeof *call->at)};
    for (int n = 0; n < word->takes; n++) call->at[n] = place_of(word, n);
    return call;
}
bool calls(const Node *node, const Word *word) {
    if (is_call(node) && node->word == word) return true;
    for (int i = 0; i < node->length; i++) if (calls(node->at[i], word)) return true;
    return false;
}

/* ---- what is known: a question, and whether it is so. `not Q` is Q, and it is not so */
Known plain_known(const Node *node, bool truth) {
    while (is_call(node) && node->word->answers == ASKS_NOT) node = node->at[0], truth = !truth;
    return (Known){node, truth, NULL};
}
void know(List *facts, Known fact) {
    Known *kept = take(sizeof *kept);
    *kept = fact;
    push(facts, kept);
}

/* ---- what a line says */
const Node *one_line(const Word *word) { /* the one line a word is, when that is its value */
    if (word->does != TREE || !body_of((Word *)word) || word->body->lines.length != 1 || changed_places(word)) return NULL;
    const Statement *line = word->body->lines.at[0];
    bool is_value = !line->question && !line->block.length && line->node && named_by(line->node) < 0;
    return is_value ? line->node : NULL;
}
int rule_place(const Word *word) { /* of `RULE when QUESTION`, the place of what it does or gives; -1 for any other word */
    if (word->does != CCODE || decides_place(word) < 0 || block_places(word)) return -1;
    unsigned later = later_places(word);
    bool one = later && !(later & (later - 1));
    return one ? __builtin_ctz(later) : -1;
}
/* what the line ASKED, a need or under `Proofs:`, says, and WHEN; or NULL */
const Node *said_by_line(Program *program, Word *asked, const Node **when) {
    const Node *line = one_line(promise_read(program, asked));
    *when = NULL;
    int rule = line && is_call(line) ? rule_place(line->word) : -1;
    if (rule < 0) return line;
    *when = line->at[decides_place(line->word)];
    return line->at[rule];
}
const Node *with_result(const Word *asked, const Node *node, const Node *result) {
    const Node *places[9] = {0};
    if (asked->about_result) places[asked->takes - 1] = result;
    return node ? filled_in(node, places, asked->takes) : NULL;
}
