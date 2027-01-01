/* When all answers of a choice but one are known not to be so, the last is. The places of the line are any values: they are filled in by
 * what is known, answer by answer, and each way to do that is tried. */
#include "last.h"

typedef struct {
    const Choice *choice;
    int from, last;    /* the answer that was just found not to be so, and the one that is left */
    int *places;       /* the thing in each, -1 when it is open; NULL when the choice has no places */
    int because[MOST_ANSWERS], reasons;
    unsigned same;     /* a bit for each answer that is taken to be the last one again */
} Search;
enum { PLACES = 9 };
#define ALL_OPEN {-1, -1, -1, -1, -1, -1, -1, -1, -1}

/* ---- a thing that a pattern is */
bool matches(const Node *pattern, int n, int *places) {
    if (!places) return thing_there(pattern, NULL) == n;
    if (pattern->what == VARIABLE) {
        int *place = &places[pattern->variable];
        if (*place < 0) *place = n;
        return *place == n;
    }
    const Thing *thing = &world->things[n];
    if (pattern->what != thing->node->what) return false;
    if (!is_call(pattern)) return thing_there(pattern, NULL) == n;
    if (pattern->word != thing->node->word || thing->node->naming) return false;
    for (int i = 0; i < pattern->length; i++) if (!matches(pattern->at[i], thing->at[i], places)) return false;
    return true;
}

/* ---- the last answer, when all others are known */
static void conclude(Search *search);
static void conclude_with(Search *search, const Node *open, const Numbers *things) { /* any of THINGS that OPEN can be */
    int before[PLACES];
    memcpy(before, search->places, sizeof before);
    for (int i = 0; i < things->length; i++) { /* it may grow */
        if (matches(open, things->at[i], search->places)) conclude(search);
        memcpy(search->places, before, sizeof before);
    }
}
static const Node *open_place(const Node *pattern, const int *places) {
    for (int i = 0; is_call(pattern) && i < pattern->length; i++) {
        const Node *part = pattern->at[i], *open = is_call(part) ? open_place(part, places) : NULL;
        if (open) return open;
        if (part->what == VARIABLE && places[part->variable] < 0) return part;
    }
    return NULL;
}
static const Node *open_phrase(const Node *pattern, const int *places) { /* a part that is a phrase, with an open place in it */
    for (int i = 0; i < pattern->length; i++) if (is_call(pattern->at[i]) && open_place(pattern->at[i], places)) return pattern->at[i];
    return NULL;
}
static bool is_spoken_of(const Node *answer, const int *places) { /* each of its parts is */
    for (int i = 0; i < answer->length; i++) if (thing_there(answer->at[i], places) < 0) return false;
    return true;
}
static bool all_are(int n, const Search *search) { /* the answers that are taken to be N again */
    for (int o = 0; o < search->choice->length; o++)
        if (has_bit(search->same, o) && thing_there(search->choice->one[o].node, search->places) != n) return false;
    return true;
}
static void conclude(Search *search) {
    if (--world->steps < 0 || world->broken >= 0) return;
    const Choice *choice = search->choice;
    const Known *last = &choice->one[search->last];
    if (search->places) {
        const Node *phrase = open_phrase(last->node, search->places), *place = phrase ? NULL : open_place(last->node, search->places);
        if (phrase) { conclude_with(search, phrase, &spoken_of(phrase->word)->things); return; }
        if (place) { conclude_with(search, place, &world->values); return; }
    }
    if (!is_spoken_of(last->node, search->places)) return;
    int n = thing_in(last->node, search->places);
    if (world->things[n].is == is_so(last->truth) || !all_are(n, search)) return;
    if (choice->from && choice->from != world->word && !usable(choice->from)) return;
    say(n, is_so(last->truth), (Because){choice->from, search->because, search->reasons});
}

/* ---- the others, from NEXT on */
static void try_rest(Search *search, int next);
static void try_with(Search *search, int next, int n) {
    search->because[search->reasons++] = n;
    try_rest(search, next + 1);
    search->reasons--;
}
static void try_each_known(Search *search, int next) {
    const Known *one = &search->choice->one[next];
    const Numbers *known = &spoken_of(one->node->word)->known[opposite(is_so(one->truth))];
    int before[PLACES];
    memcpy(before, search->places, sizeof before);
    for (int i = 0; i < known->length && world->broken < 0 && world->steps > 0; i++) {
        world->steps--;
        if (matches(one->node, known->at[i], search->places)) try_with(search, next, known->at[i]);
        memcpy(search->places, before, sizeof before);
    }
}
static void try_known(Search *search, int next) { /* there is only one it can be */
    const Known *one = &search->choice->one[next];
    int n = thing_there(one->node, NULL);
    if (n >= 0 && world->things[n].taken_up && world->things[n].is == opposite(is_so(one->truth))) try_with(search, next, n);
}
static void try_rest(Search *search, int next) {
    const Choice *choice = search->choice;
    while (next == search->from || next == search->last) next++;
    if (next >= choice->length) { conclude(search); return; }
    const Known *one = &choice->one[next], *last = &choice->one[search->last];
    if (one->truth == last->truth && one->node->word == last->node->word) {
        search->same |= 1u << next;
        try_rest(search, next + 1);
        search->same &= ~(1u << next);
    }
    if (search->places) try_each_known(search, next);
    else try_known(search, next);
}

/* ---- */
void say_always(const Choice *choice) {
    int places[PLACES] = ALL_OPEN;
    Search search = {.choice = choice, .from = -1, .places = choice->from ? places : NULL};
    conclude(&search);
}
void say_last(const Choice *choice, int from, int n) {
    for (int last = 0; last < choice->length; last++) {
        if (last == from) continue;
        int places[PLACES] = ALL_OPEN;
        Search search = {.choice = choice, .from = from, .last = last, .places = choice->from ? places : NULL, .because = {n}, .reasons = 1};
        if (!matches(choice->one[from].node, n, search.places)) return;
        try_rest(&search, 0);
    }
}
