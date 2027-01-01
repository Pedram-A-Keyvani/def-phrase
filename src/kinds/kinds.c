/* Working out kinds: what kinds of value can be where, before the app runs. It knows nothing about particular words.
 *
 *     a word in C says what it takes and gives, in its versions                                      versions.c
 *     a word of lines is followed into them, which its language reads                                bodies.c
 *     once for each of the kinds it is given: each is a function of the app                          instances.c
 *     a question about kinds may be answered by that, and then what it leaves out is never there     answers.c
 *
 * Here each line is gone through, and whatever can be in a name, or come from a word, is added to what was known. That is done until
 * nothing is new. Then no value may be lost (lost.c), and no word endless (endless.c). walks.c goes through lines for one answer. */
#include "bodies.h"
#include "endless.h"
#include "instances.h"
#include "lost.h"
#include "versions.h"

Kinds kinds_of(const Instance *instance, const Node *node) {
    bool inside = node->id >= instance->body->first && node->id <= instance->body->last;
    return inside ? instance->nodes[node->id - instance->body->first] : 0;
}
static void widen(Types *types, Kinds *known, Kinds kinds) {
    if (!(kinds & ~*known)) return;
    *known |= kinds;
    types->changed = true;
}
/* what a name can hold: a shared one, whatever any body puts in it */
static Kinds *held_by(const Instance *instance, int name) {
    Global *global = global_of(&instance->body->scope, name);
    return global ? &global->kinds : &instance->variables[name];
}
static Kinds as_item(Kinds kinds) { return BASE(listed(kinds)) & KINDS; }

typedef enum { AS_A_LIST, AS_IT_COMES } Comes; /* a range or a stream: only `for each` sees one as it comes */
static Kinds value_kinds(Types *types, Instance *instance, Node *node, Comes comes);
static Kinds lines_kinds(Types *types, Instance *instance, List *lines, Kinds before);

/* ---- what goes in a list
 * It widens the kinds of the list's items, at each use. What a word gives back can be what it was given, so what goes in that goes in
 * those. */
static void add_items(Types *types, Instance *instance, const Node *node, Kinds items) {
    bool name = node->what == VARIABLE;
    Kinds kinds = name ? *held_by(instance, node->variable) : kinds_of(instance, node);
    if (!items || !(kinds & LIST)) return;
    if (name) {
        widen(types, held_by(instance, node->variable), ITEMS(items));
        Word *word = instance->word;
        if (word && node->variable < word->takes) widen(types, &word->puts_in[node->variable], items); /* a place of the word's own: the list is its caller's */
    } else if (is_call(node))
        for (int n = 0; n < node->word->takes; n++) add_items(types, instance, node->at[n], items);
}
/* A word in C puts in a list only what it keeps, and `for each` the item that its lines set. */
static Kinds kinds_kept(const Instance *instance, const Node *node, const Kinds *given) {
    const Word *word = node->word;
    Kinds kept = 0;
    for (int n = 0; n < word->takes; n++) if (has_bit(word->keeps, n)) kept |= as_item(given[n]);
    if (!word->sets_name || !node->naming) return kept;
    int name = named_by(node);
    for (int n = 0; n < word->takes; n++)
        if (has_bit(block_places(word), n) && sets(&node->at[n]->block, name)) kept |= BASE(*held_by(instance, name)) & KINDS;
    return kept;
}
static void put_in_lists(Types *types, Instance *instance, const Node *node, const Kinds *given) {
    const Word *word = node->word;
    bool in_c = word->does == CCODE;
    Kinds kept = in_c ? kinds_kept(instance, node, given) : 0;
    for (int n = 0; n < word->takes; n++) {
        bool no_list = n == node->naming - 1 || n == word->set_from || (in_c && has_bit(word->keeps, n));
        if (!no_list) add_items(types, instance, node->at[n], in_c ? kept : word->puts_in[n]); /* a def, in the list given in a place, what it puts in that place */
    }
}

/* ---- a word */
/* false when no value ever gets to one of its places */
static bool give_kinds(Types *types, Instance *instance, const Node *node, Kinds *given) {
    const Word *word = node->word;
    unsigned later = later_places(word);
    bool reached = true;
    for (int n = 0; n < word->takes; n++) {
        if (has_bit(later, n)) continue;
        given[n] = n == node->naming - 1 ? TEXT : value_kinds(types, instance, node->at[n], takes_as_read(word, n) ? AS_IT_COMES : AS_A_LIST);
        reached &= given[n] != 0;
    }
    if (!later) return reached;
    unsigned skipped = unchosen_places(instance, node); /* asked once the question's kinds are known; what it leaves out is never worked out */
    for (int n = 0; n < word->takes; n++)
        if (has_bit(later, n)) given[n] = has_bit(skipped, n) ? 0 : value_kinds(types, instance, node->at[n], AS_A_LIST);
    return reached;
}
/* what the later places of a word that ends give is what the word it ends gives */
static void end_with(Types *types, Instance *instance, const Node *node, const Kinds *given) {
    if (instance == types->instances.at[0]) return;
    unsigned later = later_places(node->word);
    for (int n = 0; n < node->word->takes; n++) {
        if (!has_bit(later, n)) continue;
        bool stops = is_call(node->at[n]) && node->at[n]->word->stops;
        if (!stops) widen(types, &instance->result, listed(given[n]));
    }
}
static Kinds def_kinds(Types *types, Instance *instance, const Node *node, const Kinds *given) {
    Word *word = node->word;
    each(Word, need, needs_asked(word)) called(types, promise_read(types->program, need), given);
    const Functions all = functions_for(types->program, word, given);
    unsigned changed = changed_places(word);
    Kinds kinds = 0, takes[8];
    for (int f = 0; f < all.count; f++) {
        const Instance *to = function_at(types, word, &all, f, takes);
        kinds |= to->result;
        for (int n = 0; changed && n < word->takes; n++) /* the name gets what the def sets its place to */
            if (has_bit(changed, n) && node->at[n]->what == VARIABLE) widen(types, held_by(instance, node->at[n]->variable), to->variables[n]);
    }
    return kinds;
}
static Kinds word_kinds(Types *types, Instance *instance, const Node *node, Comes comes) {
    const Word *word = node->word;
    Kinds given[8];
    if (!give_kinds(types, instance, node, given)) return 0;
    put_in_lists(types, instance, node, given);
    if (word->sets_name && node->naming) { /* its C sets the name, to a place's value or as its version says, and may give a value too */
        widen(types, held_by(instance, named_by(node)), word->set_from >= 0 ? given[word->set_from] : kinds_set(word, given));
        return given_back(word, given);
    }
    if (word->ends) { end_with(types, instance, node, given); return NOTHING; }

    Kinds kinds = word->does == CCODE ? given_back(word, given) : def_kinds(types, instance, node, given);
    if (!node->naming) return comes == AS_IT_COMES ? kinds : listed(kinds);
    widen(types, held_by(instance, named_by(node)), listed(kinds));
    return NOTHING;
}

/* ---- a value */
static Kinds list_kinds(Types *types, Instance *instance, const Node *node) {
    Kinds kinds = LIST;
    for (int i = 0; i < node->length; i++) kinds |= ITEMS(as_item(value_kinds(types, instance, node->at[i], AS_A_LIST)));
    return kinds;
}
static Kinds kinds_now(Types *types, Instance *instance, Node *node, Comes comes) {
    switch (node->what) {
    case INTEGER: return INT;
    case REAL: return FLOAT;
    case STRING_VALUE: return TEXT;
    case VARIABLE: return *held_by(instance, node->variable);
    case LIST_VALUE: return list_kinds(types, instance, node);
    case BLOCK: lines_kinds(types, instance, &node->block, 0); return NOTHING;
    case CALL: break;
    }
    return word_kinds(types, instance, node, comes);
}
static Kinds value_kinds(Types *types, Instance *instance, Node *node, Comes comes) {
    Kinds *known = &instance->nodes[node->id - instance->body->first];
    widen(types, known, kinds_now(types, instance, node, comes));
    return *known;
}

/* ---- lines: what they can give, when those before them give BEFORE. It is the value of the last line that has one */
static Kinds lines_kinds(Types *types, Instance *instance, List *lines, Kinds before) {
    Kinds result = before;
    each(Statement, line, lines) {
        Kinds kinds = value_kinds(types, instance, line->node, AS_A_LIST);
        if (line->question) {
            Node *asked = line_before(line);
            if (asked) result |= lines_kinds(types, instance, &asked->block, result);
            result |= lines_kinds(types, instance, &line->block, result);
        }
        else if (surely_ends(instance, line->node)) return 0; /* the lines below it never run */
        else if (kinds & NOTHING) result |= kinds & ~NOTHING;
        else result = kinds; /* 0: not known yet, as a word called for the first time */
    }
    return result;
}

/* ---- the program */
static Instance *own_lines(Program *program) {
    Instance *main = take(sizeof *main);
    main->body = read_all(program);
    main->variables = take(main->body->scope.names.length * sizeof(Kinds));
    main->nodes = take((main->body->last - main->body->first + 1) * sizeof(Kinds));
    return main;
}
static void go_through(Types *types) {
    lines_kinds(types, types->instances.at[0], &((Instance *)types->instances.at[0])->body->lines, 0);
    for (size_t i = 1; i < types->instances.length; i++) { /* it grows as calls are found */
        Instance *instance = types->instances.at[i];
        widen(types, &instance->result, lines_kinds(types, instance, &instance->body->lines, NOTHING));
    }
}
static void nothing_is_lost(const Types *types) {
    each(const Instance, instance, &types->instances) {
        const Word *word = instance->word;
        const Source *source = word ? word->line->source : types->program->top; /* what runs while compiling has no top */
        if (source && source->sentences) none_lost(instance, &instance->body->lines, word ? THE_LAST_IS_GIVEN : EACH_IS_SAID);
    }
}
Types *work_out(Program *program) {
    Types *types = take(sizeof *types);
    types->program = program;
    push(&types->instances, own_lines(program));
    do {
        types->changed = false;
        go_through(types);
    } while (types->changed);
    none_endless(program);
    nothing_is_lost(types);
    return types;
}
