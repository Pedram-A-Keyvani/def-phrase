/* Words that never end: those that can only call themselves, as `ping` that says `pong`, which says `ping`. A word comes back when some
 * way through it says only words that do, so those are found again and again until no more are; what is left never ends. */
#include "endless.h"
#include "walks.h"

/* ---- whether lines give up, or say a word that may: ending on purpose is no mistake */
static bool stops_it(const Node *node) { return is_call(node) && (node->word->stops || node->word->gives_up); }
static bool may_give_up(const List *lines);
static bool node_may_give_up(const Node *node) {
    if (!node) return false;
    if (stops_it(node) || may_give_up(&node->block)) return true;
    for (int n = 0; n < node->length; n++) if (node_may_give_up(node->at[n])) return true;
    return false;
}
static bool may_give_up(const List *lines) {
    each(const Statement, line, lines) if (node_may_give_up(line->node) || may_give_up(&line->block)) return true;
    return false;
}

/* ---- whether one of the lines may end the word, or give up */
static const Word *caught(const Node *node);
static bool may_leave(const List *lines);
static bool node_may_leave(const Node *node) {
    if (!node) return false;
    if (stops_it(node) || may_leave(&node->block)) return true;
    bool ends = is_call(node) && node->word->ends;
    for (int n = 0; n < node->length; n++) {
        if (ends && caught(node->at[n])) return false; /* `ping N when N > 3`: it would end with a value that never comes */
        if (!ends && node_may_leave(node->at[n])) return true;
    }
    return ends;
}
static bool may_leave(const List *lines) {
    each(const Statement, line, lines) if (node_may_leave(line->node) || may_leave(&line->block)) return true;
    return false;
}

/* ---- the word that lines surely say, and that is not known to come back; or NULL */
static const Word *caught_in(const List *lines, const Line **where) {
    each(const Statement, line, lines) {
        *where = line->line;
        if (node_may_leave(line->node) || may_leave(&line->block)) return NULL;
        const Word *found = caught(line->node);
        if (found) return found;
    }
    return NULL;
}
/* of its later places one is surely worked out: what it ends with, `otherwise RULE.`, or one of two, `VALUE if QUESTION otherwise OTHER` */
static bool one_is_worked_out(const Word *word) {
    int later = __builtin_popcount(later_places(word));
    return decides_place(word) < 0 ? word->ends && later == 1 : later == 2;
}
static const Word *caught_in_each(const Node *node, unsigned places) { /* whichever it is */
    const Word *first = NULL;
    for (int n = 0; n < node->length; n++) {
        if (!has_bit(places, n)) continue;
        const Word *found = caught(node->at[n]);
        if (!found) return NULL;
        if (!first) first = found;
    }
    return first;
}
static const Word *caught(const Node *node) {
    if (!node) return NULL;
    const Line *where;
    if (node->what == BLOCK) return caught_in(&node->block, &where);
    unsigned later = is_call(node) ? later_places(node->word) : 0;
    for (int n = 0; n < node->length; n++) {
        const Word *found = has_bit(later, n) ? NULL : caught(node->at[n]);
        if (found) return found;
    }
    if (!is_call(node)) return NULL;
    const Word *word = node->word;
    if (word->does == TREE && word->body && !word->comes_back) return word;
    return one_is_worked_out(word) ? caught_in_each(node, later) : NULL;
}

/* ---- of all words */
static List words_with_lines(const Program *program) {
    List words = {0};
    const List all = words_of_program(program);
    each(Word, word, &all) {
        if (word->does != TREE || !word->body || word->promise_of) continue;
        word->comes_back = word->gives_up = false;
        push(&words, word);
    }
    return words;
}
static void find_giving_up(const List *words) {
    for (bool more = true; more;) {
        more = false;
        each(Word, word, words) if (!word->gives_up && may_give_up(&word->body->lines)) word->gives_up = more = true;
    }
}
static List never_back(List words) {
    for (size_t before = words.length + 1; words.length < before;) {
        List left = {0};
        const Line *where;
        each(Word, word, &words) {
            word->comes_back = !caught_in(&word->body->lines, &where);
            if (!word->comes_back) push(&left, word);
        }
        before = words.length, words = left;
    }
    return words;
}
static void fail_endless(const Word *word, size_t most) {
    const Line *where, *further;
    const Word *first = caught_in(&word->body->lines, &where), *next = first;
    for (size_t steps = 0; next != word && steps < most; steps++) next = caught_in(&next->body->lines, &further);
    if (next != word) return; /* it says one that never ends: that one is what is wrong */
    const char *phrase = phrase_text(word, 0);
    if (first == word) fail(where, "`%s` never ends: every way through it says `%s` again. Give it one that does not", phrase, phrase);
    fail(where, "`%s` never ends: every way through it says `%s`, which says `%s` again. Give one of them a way that does not", phrase, phrase_text(first, 0), phrase);
}
void none_endless(const Program *program) {
    const List words = words_with_lines(program);
    find_giving_up(&words);
    const List left = never_back(words);
    each(const Word, word, &left) fail_endless(word, left.length);
}
