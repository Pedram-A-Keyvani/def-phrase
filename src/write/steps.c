/* Whole numbers that cannot reach 2^61 either way: a sum or difference of two of them fits in 64 bits, so a word that is `as_c` + or -
 * is C's own + or - for them, with no check, and GCC can count a loop's turns ahead and run it several items at a time.
 *
 * A name of a word's own is such a number when every line that sets it gives a number written as text of at most 2^32 either way,
 * itself, or itself plus or minus 1, as `count is count + 1`. From 2^32 it takes 2^61 - 2^32 steps of one to reach 2^61: more than 70
 * years at a billion a second, which no app runs. */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include "steps.h"
#include "values.h"
#define SMALL_START (INT64_C(1) << 32)
#define SMALL (INT64_C(1) << 61)

static bool literal_within(const Node *node, int64_t most) {
    if (node->what != INTEGER) return false;
    errno = 0;
    long long n = strtoll(node->text, NULL, 10);
    return !errno && n <= most && n >= -most;
}
static bool is_one(const Node *node) { return node->what == INTEGER && same(node->text, "1"); }
static bool is_name(const Node *node, int n) { return node->what == VARIABLE && node->variable == n; }

/* the places whose value a word in C gives, as `A if Q otherwise B` does */
static unsigned places_it_gives(const Word *word) {
    unsigned places = 0;
    if (word->does == CCODE) each(const Version, version, &word->versions) places |= version->gives_places;
    return places;
}
/* what a line may set the name to: a small start, the name, or a step from it */
static bool is_step(const Node *node, int n) {
    if (literal_within(node, SMALL_START) || is_name(node, n)) return true;
    if (node->what != CALL || node->naming) return false;
    unsigned gives = places_it_gives(node->word);
    if (gives) {
        for (int p = 0; p < node->length; p++) if (has_bit(gives, p) && !is_step(node->at[p], n)) return false;
        return true;
    }
    if (!node->word->adds) return false;
    const Node *a = node->at[0], *b = node->at[1];
    return (is_name(a, n) && is_one(b)) || (node->word->adds == '+' && is_one(a) && is_name(b, n));
}

/* whether the lines set the name only by steps */
static bool lines_step(const List *lines, int n);
static bool steps_only(const Node *node, int n) {
    if (!node) return true;
    if (named_by(node) == n) {
        int from = node->word->set_from;
        if (from < 0 || !is_step(node->at[from], n)) return false;
    }
    for (int i = 0; i < node->length; i++) if (i != node->naming - 1 && !steps_only(node->at[i], n)) return false;
    return lines_step(&node->block, n);
}
static bool lines_step(const List *lines, int n) {
    each(const Statement, line, lines) if (!steps_only(line->node, n) || !lines_step(&line->block, n)) return false;
    return true;
}
bool is_small(const Writer *w, const Node *node) {
    if (literal_within(node, SMALL)) return true;
    if (node->what != VARIABLE) return false;
    int n = node->variable;
    bool its_own = n >= scope_of(w)->parameters && !global_of(scope_of(w), n);
    return its_own && variable_kinds(w, n) == INT && lines_step(&w->instance->body->lines, n);
}
