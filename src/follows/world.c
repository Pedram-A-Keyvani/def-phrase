/* What a goal and the facts speak of, and what is known of it. Only these things are ever spoken of, so it ends. */
#include <stdint.h>
#include "world.h"

World *world;

void add_number(Numbers *numbers, int n) {
    if (numbers->length == numbers->room) {
        int room = numbers->room * 2 + 8, *more = take(room * sizeof *more);
        if (numbers->length) memcpy(more, numbers->at, numbers->length * sizeof *more);
        numbers->at = more, numbers->room = room;
    }
    numbers->at[numbers->length++] = n;
}

/* ---- phrases, found by their word */
static Phrase **room_of(const Word *word) {
    size_t at = ((uintptr_t)word >> 4) * 31 % world->phrases_room;
    while (world->phrases[at] && world->phrases[at]->word != word) at = (at + 1) % world->phrases_room;
    return &world->phrases[at];
}
static void more_phrases(void) {
    world->phrases_room = world->phrases_room * 2 + 64;
    world->phrases = take(world->phrases_room * sizeof *world->phrases);
    each(Phrase, phrase, &world->spoken) *room_of(phrase->word) = phrase;
}
Phrase *spoken_of(Word *word) {
    if ((int)world->spoken.length * 2 >= world->phrases_room) more_phrases();
    Phrase **found = room_of(word);
    if (*found) return *found;
    Phrase *made = take(sizeof *made);
    made->word = word;
    push(&world->spoken, made);
    return *found = made;
}

/* ---- things, found by their mark */
static void put_by_mark(int n) {
    size_t at = world->things[n].mark % world->places;
    while (world->found[at]) at = (at + 1) % world->places;
    world->found[at] = n + 1;
}
static void more_things(void) {
    world->room = world->room * 2 + 64;
    Thing *more = take(world->room * sizeof *more);
    if (world->length) memcpy(more, world->things, world->length * sizeof *more);
    world->things = more;
    world->places = world->room * 2 + 1;
    world->found = take(world->places * sizeof *world->found);
    for (int n = 0; n < world->length; n++) put_by_mark(n);
}
static int new_thing(const Node *node, size_t mark, const int *at) {
    if (world->length == world->room) more_things();
    int n = world->length++;
    Thing *made = &world->things[n];
    *made = (Thing){.node = node, .mark = mark};
    if (at) memcpy(made->at, at, sizeof made->at);
    put_by_mark(n);
    if (!at) return n;
    made->phrase = spoken_of(node->word);
    add_number(&made->phrase->things, n);
    if (node->word->answers == ASKS_KIND) answer_kind(n);
    return n;
}

typedef enum { LOOK, MAKE } Wanted;
static int number_of(const Node *node, const int *places, Wanted wanted);
static bool is_written(const Node *node) { return node->what == VARIABLE || node->what == INTEGER || node->what == REAL || node->what == STRING_VALUE; }
static bool is_same(const Thing *thing, const Node *node, const int *at) {
    if (thing->node->what != node->what) return false;
    if (is_call(node)) return thing->node->word == node->word && !memcmp(thing->at, at, sizeof thing->at);
    return node->what == VARIABLE ? thing->node->variable == node->variable : same(thing->node->text, node->text);
}
static int found_thing(const Node *node, size_t mark, const int *at) {
    if (!world->places) return -1;
    for (size_t h = mark % world->places; world->found[h]; h = (h + 1) % world->places) {
        int n = world->found[h] - 1;
        if (world->things[n].mark == mark && is_same(&world->things[n], node, at)) return n;
    }
    return -1;
}
static int number_of_written(const Node *node, Wanted wanted) {
    size_t mark = node->what * 31u;
    if (node->what == VARIABLE) mark += node->variable;
    else for (const char *c = node->text; *c; c++) mark = mark * 33 + (unsigned char)*c;
    int n = found_thing(node, mark, NULL);
    return n >= 0 || wanted == LOOK ? n : new_thing(node, mark, NULL);
}
static const Node *written_out(const Node *node, const int *at) { /* with what its places stand for */
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)world->things[at[i]].node;
    return made;
}
/* what is not steady may be answered another way each time: it is never the same as another */
static int number_of_call(const Node *node, const int *places, Wanted wanted) {
    bool once = !steady(node->word);
    if (once && wanted == LOOK) return -1;
    int at[8] = {0};
    size_t mark = node->what * 31u + ((uintptr_t)node->word >> 4);
    for (int i = 0; i < node->length; i++) {
        at[i] = number_of(node->at[i], places, wanted);
        if (at[i] < 0) return -1;
        mark = mark * 1000003 + at[i];
    }
    int n = once ? -1 : found_thing(node, mark, at);
    if (n >= 0 || wanted == LOOK) return n;
    return new_thing(places ? written_out(node, at) : node, mark, at);
}
static int number_of(const Node *node, const int *places, Wanted wanted) {
    if (node->what == VARIABLE && places && node->variable < 9) return places[node->variable];
    if (is_written(node)) return number_of_written(node, wanted);
    if (is_call(node) && node->length <= 8 && !node->naming) return number_of_call(node, places, wanted);
    return wanted == LOOK ? -1 : new_thing(node, world->length, NULL); /* never the same as another */
}
int thing(const Node *node) { return number_of(node, NULL, MAKE); }
int thing_in(const Node *node, const int *places) { return number_of(node, places, MAKE); }
int thing_there(const Node *node, const int *places) { return number_of(node, places, LOOK); }

void add_value(int n) {
    if (world->things[n].is_value) return;
    world->things[n].is_value = true;
    add_number(&world->values, n);
}

/* ---- what is known of them */
static void set_known(int n, Is is, Because why) {
    Thing *thing = &world->things[n];
    thing->is = is, thing->from = why.from, thing->reasons = why.count;
    if (why.count) memcpy(thing->because, why.things, why.count * sizeof *why.things);
}
void say(int n, Is is, Because why) {
    Is before = world->things[n].is;
    if (before == is || world->broken >= 0) return;
    if (before == OPEN) {
        set_known(n, is, why);
        add_number(&world->fresh, n);
        return;
    }
    world->broken = n;
    world->broken_too = new_thing(world->things[n].node, 0, NULL);
    set_known(world->broken_too, is, why);
}
