/* What kind a value is, `PLACE is a whole number`: how it is written may say, and what is known of it says more. A number is no text, a
 * whole number is a number, and what is no number is no whole number. */
#include "world.h"

/* ---- the kinds a value can be of, by how it is written or what a word in C gives; 0 when they are not sure */
static Kinds sure_kinds(const Node *node);
static Kinds sure_of_version(const Version *version, const Node *call) {
    if (!version->gives_places) return version->gives ? gives(version) : 0;
    Kinds kinds = 0;
    for (int p = 0; p < call->length; p++) {
        if (!has_bit(version->gives_places, p)) continue;
        Kinds one = sure_kinds(call->at[p]); /* it gives the value of that place */
        if (!one) return 0;
        kinds |= one;
    }
    return kinds;
}
static Kinds sure_of_call(const Node *call) {
    if (call->word->does != CCODE) return 0;
    Kinds kinds = 0;
    each(const Version, version, &call->word->versions) {
        Kinds one = sure_of_version(version, call);
        if (!one) return 0;
        kinds |= one;
    }
    return kinds;
}
static Kinds sure_kinds(const Node *node) {
    switch (node->what) {
    case INTEGER: return INT;
    case REAL: return INT | FLOAT;
    case STRING_VALUE: return TEXT;
    case LIST_VALUE: return LIST;
    case VARIABLE: return node->made_by ? sure_kinds(node->made_by) : 0;
    case CALL: return sure_of_call(node);
    default: return 0;
    }
}

/* ---- what one answer says of another question about the same value */
bool asks_kind(const Thing *thing) { return is_call(thing->node) && thing->node->word->answers == ASKS_KIND && steady(thing->node->word); }
static void say_other(int known, int other) {
    const Thing *from = &world->things[known], *to = &world->things[other];
    if (known == other || from->is == OPEN || from->at[0] != to->at[0]) return;
    Kinds is = from->node->word->asks, asked = to->node->word->asks;
    const Because why = {NULL, &known, 1};
    if (from->is == SO && !(is & ~asked)) say(other, SO, why);
    else if (from->is == SO ? !(is & asked) : !(asked & ~is)) say(other, NOT_SO, why);
}
void say_other_kinds(int n) {
    for (int i = 0; i < world->kinds_asked.length; i++) say_other(n, world->kinds_asked.at[i]);
}
void answer_kind(int n) {
    const Node *node = world->things[n].node;
    Kinds sure = BASE(sure_kinds(node->at[0])), asked = node->word->asks;
    if (sure && !(sure & ~asked)) say(n, SO, GIVEN);
    else if (sure && !(sure & asked)) say(n, NOT_SO, GIVEN);
    if (!asks_kind(&world->things[n])) return;
    for (int i = 0; i < world->kinds_asked.length; i++) say_other(world->kinds_asked.at[i], n);
    add_number(&world->kinds_asked, n);
}
