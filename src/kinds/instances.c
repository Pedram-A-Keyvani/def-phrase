/* A word of lines for the kinds it is given: each is a function of the app. A word is made once for each kind its places can be, and a
 * call goes straight to the one it needs, or chooses by the tags as the app runs. */
#include <stdint.h>
#include "instances.h"
#include "bodies.h"

/* ---- thin words: they call none but thin ones
 * Such a word cannot call itself, and its C words pick a version as they run, as a C word that takes any value does: one function for
 * all the kinds it is given costs no more than one for each, and saves the caller a choice by the tags. A word that is still being
 * worked out is not thin, so words that call each other are not. */
enum { NOT_KNOWN, BEING_WORKED_OUT, THIN, NOT_THIN };
static bool node_reaches_def(Program *program, const Node *node) {
    if (!node) return false;
    if (is_call(node) && node->word->does == TREE && !thin(program, node->word)) return true;
    for (int i = 0; i < node->length; i++) if (node_reaches_def(program, node->at[i])) return true;
    return reaches_def(program, &node->block);
}
bool reaches_def(Program *program, const List *lines) {
    each(const Statement, line, lines) if (node_reaches_def(program, line->node) || reaches_def(program, &line->block)) return true;
    return false;
}
bool thin(Program *program, Word *word) {
    if (word->does != TREE) return false;
    if (word->thinness == NOT_KNOWN) {
        const Body *body = read_body(program, word);
        word->thinness = BEING_WORKED_OUT;
        word->thinness = reaches_def(program, &body->lines) ? NOT_THIN : THIN;
    }
    return word->thinness == THIN;
}

/* ---- which functions */
/* A place given lists alone, whose items can be of more than one kind, has a function for each of those that a list keeps bare. */
static Kinds kinds_split(Kinds given) {
    if (BASE(given) != LIST) return 0;
    Kinds items = ITEMS_OF(given), bare = items & ONE_KIND;
    bool one_kind = items == bare && __builtin_popcount(bare) == 1; /* it is told already */
    return one_kind ? 0 : bare;
}
static void none_yet(Functions *all, int place) { all->ways[place] = 0, all->split[place] = 0; }
static void add_way(Functions *all, int place, Kinds kinds) { all->at[place][all->ways[place]++] = kinds; }
typedef enum { FOR_EACH_KIND, FOR_ANY_KIND } Made;
static void add_ways(Functions *all, int place, Kinds given, Made made) {
    Kinds split = all->split[place] = kinds_split(given);
    for (Kinds rest = split; rest; rest &= rest - 1) add_way(all, place, LIST | ITEMS(rest & -rest));
    if (made == FOR_ANY_KIND) { add_way(all, place, given); return; }
    for (Kinds rest = BASE(given); rest; rest &= rest - 1) {
        Kinds one = rest & -rest;
        add_way(all, place, one == LIST ? given & LISTS : one); /* of a list, the rest: a list of any of them */
    }
}
Functions functions_for(Program *program, Word *word, const Kinds *given) {
    Functions all;
    all.count = 1;
    unsigned changed = changed_places(word);
    Made made = thin(program, word) ? FOR_ANY_KIND : FOR_EACH_KIND;
    for (int n = 0; n < word->takes; n++) {
        none_yet(&all, n);
        if (has_bit(changed, n)) add_way(&all, n, given[n]); /* the caller's name itself, held as the caller holds it */
        else add_ways(&all, n, given[n], made);
        if (all.count <= MOST) all.count *= all.ways[n];
    }
    if (all.count <= MOST) return all;
    all.count = 1; /* too many: one that takes anything */
    for (int n = 0; n < word->takes; n++) none_yet(&all, n), add_way(&all, n, ANY);
    return all;
}
Instance *function_at(Types *types, Word *word, const Functions *all, int n, Kinds *takes) {
    for (int place = 0; place < word->takes; place++) {
        takes[place] = all->at[place][n % all->ways[place]];
        n /= all->ways[place];
    }
    return instance_for(types, word, takes);
}
Kinds called(Types *types, Word *word, const Kinds *given) {
    const Functions all = functions_for(types->program, word, given);
    Kinds takes[8], kinds = 0;
    for (int n = 0; n < all.count; n++) kinds |= function_at(types, word, &all, n, takes)->result;
    return kinds;
}

/* ---- a function, made when it is first asked for */
static Instance **made_at(Types *types, const Word *word, const Kinds *given) {
    size_t at = (uintptr_t)word >> 4;
    for (int n = 0; n < word->takes; n++) at = at * 31 + given[n];
    return &types->made[(at ^ at >> 8) % (sizeof types->made / sizeof *types->made)];
}
static Kinds *kinds_kept(size_t room, const Kinds *given, int count) { return memcpy(take(room * sizeof *given), given, count * sizeof *given); }
Instance *instance_for(Types *types, Word *word, const Kinds *given) {
    for (Instance *made = *made_at(types, word, given); made; made = made->next)
        if (made->word == word && !memcmp(made->given, given, word->takes * sizeof *given)) return made;
    Body *body = read_body(types->program, word); /* which may make others */
    Instance **first = made_at(types, word, given), *instance = take(sizeof *instance);
    *instance = (Instance){
        .word = word, .body = body, .number = types->instances.length, .next = *first,
        .given = kinds_kept(word->takes, given, word->takes),
        .variables = kinds_kept(body->scope.names.length, given, word->takes),
        .nodes = take((body->last - body->first + 1) * sizeof(Kinds)),
    };
    *first = instance;
    push(&types->instances, instance);
    types->changed = true;
    return instance;
}
