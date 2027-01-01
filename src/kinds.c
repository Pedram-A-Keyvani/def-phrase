/* Working out kinds. It knows nothing about particular words: a C word says what it
 * takes and gives in its versions, and a def-phrase word is followed into its body,
 * once for each combination of kinds it is given. It repeats until nothing is new. */
#include "inside.h"
#include <stdint.h>
#include <string.h>

Kinds takes(const char *kind) {
    static const struct { const char *name; Kinds kinds; } known[] = {{"value", ANY}, {"int", INT}, {"float", FLOAT}, {"bool", BOOL}, {"text", TEXT}, {"list", LISTS}, {"table", TABLE}, {"range", RANGE}, {"stream", STREAM},
                                                                      {"list of int", LIST | ITEMS(INT)}, {"list of float", LIST | ITEMS(FLOAT)}, {"list of text", LIST | ITEMS(TEXT)}, {"list of bool", LIST | ITEMS(BOOL)}};
    for (size_t i = 0; i < sizeof known / sizeof *known; i++)
        if (!strcmp(kind, known[i].name)) return known[i].kinds;
    return NOTHING;
}
Kinds gives(const Version *version) {
    if (!version->gives) return NOTHING;
    Kinds kinds = 0;
    for (size_t i = 0; i < version->among.length; i++) kinds |= takes(version->among.at[i]);
    return kinds;
}

/* what a version's place takes: `value` takes a range or stream too, where one is kept as it is */
void kinds_known(Word *word) {
    each(Version, version, &word->versions)
        for (int n = 0; n < word->takes; n++)
            if (version->given[n]) version->accepts[n] = takes(version->given[n]) | (same_text(version->given[n], "value") ? AS_READ : 0);
}
/* Whether a place that takes ACCEPTED can be given something of GIVEN, and whether all of it: a
 * place for a list of one kind takes a list whose items can only be of that kind */
static bool can_take(Kinds given, Kinds accepted) {
    if (BASE(given) & BASE(accepted) & ~LIST) return true;
    if (!(given & accepted & LIST)) return false;
    Kinds wanted = ITEMS_OF(accepted), have = ITEMS_OF(given);
    return wanted == KINDS || !have || (have & wanted);
}
static bool takes_all(Kinds given, Kinds accepted) {
    if (BASE(given) & ~BASE(accepted)) return false;
    return !(given & LIST) || !(ITEMS_OF(given) & ~ITEMS_OF(accepted));
}
int version_for(const Word *word, const Kinds *given, bool *certain) {
    unsigned later = later_places(word);
    int decides = decides_place(word);
    for (size_t k = 0; k < word->versions.length; k++) {
        const Version *version = word->versions.at[k];
        bool can = true, sure = true;
        for (int n = 0; n < word->takes; n++) {
            if (later & 1u << n || n == word->sets_name - 1) continue; /* worked out where the C uses it, or a name it sets */
            Kinds accepted = n == decides ? ~(Kinds)0 : version->accepts[n]; /* a question takes any value's truth */
            can &= can_take(given[n], accepted);
            sure &= takes_all(given[n], accepted);
        }
        if (can) {
            if (certain) *certain = sure;
            return k;
        }
    }
    return -1;
}
/* a later place is worked out where the C uses it, whatever it gives; only a step place, given `nothing`, takes no value */
static bool takes_later(const Word *word, const Version *version, int n, Kinds given) {
    return block_places(word) & 1u << n || strcmp(version->given[n], "nothing") || !(given & ~NOTHING);
}
int sure_version(const Word *word, const Kinds *given) {
    unsigned later = later_places(word);
    int decides = decides_place(word);
    for (size_t k = 0; k < word->versions.length; k++) {
        const Version *version = word->versions.at[k];
        bool sure = true;
        for (int n = 0; n < word->takes; n++) {
            if (n == word->sets_name - 1 || n == decides) continue;
            if (later & 1u << n) { sure &= takes_later(word, version, n, given[n]); continue; }
            sure &= takes_all(given[n], version->accepts[n]);
        }
        if (sure) return k;
    }
    return -1;
}
bool in_place_word(const Word *word) { return word->does == CCODE && (later_places(word) || word->ends || word->sets_name); }
bool takes_as_read(const Word *word, int place) {
    if (word->does != CCODE) return false;
    for (size_t k = 0; k < word->versions.length; k++) {
        const char *given = ((const Version *)word->versions.at[k])->given[place];
        if (given && (!strcmp(given, "range") || !strcmp(given, "stream"))) return true;
    }
    return false;
}
/* what the name a word's C sets can hold: for each kind the others can be, the kind of that place in
 * the version that takes it */
static Kinds set_kinds(const Word *word, const Kinds *given) {
    Kinds each[8], kinds = 0;
    for (int n = 0; n < word->takes; n++) each[n] = later_places(word) & 1u << n ? NOTHING : !n || n == decides_place(word) ? INT : given[n];
    for (int c = 0, all = combinations(each, word->takes); c < all; c++) {
        Kinds one[8];
        combination(each, word->takes, c, one);
        int k = sure_version(word, one);
        if (k >= 0) kinds |= takes(((const Version *)word->versions.at[k])->given[0]);
    }
    return kinds;
}
/* every version a call can reach gives what it gives */
/* what a variable can hold: a shared one, whatever any body puts in it */
static Kinds *variable(Instance *instance, size_t n) {
    Global *global = global_of(&instance->body->scope, n);
    return global ? &global->kinds : &instance->variables[n];
}

/* ---- the tree's numbers: every node a reader makes is numbered, a body's from first to last */
static int made;
void kinds_remember(void) { remember(&made, sizeof made); }
int node_numbered(void) { return ++made; }
int node_count(void) { return made; }
Global *global_of(const Scope *scope, size_t n) {
    return n < scope->globals.length ? scope->globals.at[n] : NULL;
}
/* ---- how often each word is used, by its number; a word made for one use counts for its own */
static int *uses;
static void count_lines(const Program *program, const List *statements);
static void count_node(const Program *program, const Node *node) {
    if (!node) return;
    if (node->word && node->word->number >= 0 && (size_t)node->word->number < program->words.length) uses[node->word->number]++;
    for (int i = 0; i < node->length; i++) count_node(program, node->at[i]);
    count_lines(program, &node->block); /* the lines under it, a place of a phrase */
}
static void count_lines(const Program *program, const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *statement = statements->at[i];
        count_node(program, statement->node);
        count_lines(program, &statement->block);
    }
}
/* the uses in MAIN and in every body that has been read: all of them here, and while compiling
 * only those the lines came to */
void count_uses(const Program *program, const Body *main, int *counts) {
    uses = counts;
    count_lines(program, &main->lines);
    for (size_t i = 0; i < program->words.length + program->made.length; i++) {
        const Word *word = i < program->words.length ? program->words.at[i] : program->made.at[i - program->words.length];
        if (word->does == TREE && word->body) count_lines(program, &word->body->lines);
        for (size_t p = 0; p < word->promises.length + word->needed.length; p++) {
            const Word *asked = p < word->promises.length ? word->promises.at[p] : word->needed.at[p - word->promises.length];
            if (asked->body) count_lines(program, &asked->body->lines);
        }
    }
}

/* Under `Proofs:`, `the result` is a place after the word's own, given what the def gave; it is said nowhere else. Nor is
 * `it ends`, which is under the `Proofs:` of a word that holds lines */
static bool is_result(const Word *word) { return word->is_result; }
static bool is_end(const Word *word) { return word->is_end; }
static const Word *said_in(const List *lines, const Line **where, bool is(const Word *));
static const Word *said_in_node(const Node *node, bool is(const Word *)) {
    if (!node) return NULL;
    if (node->what == CALL && is(node->word)) return node->word;
    const Word *found = NULL;
    for (int i = 0; i < node->length && !found; i++) found = said_in_node(node->at[i], is);
    return found ? found : said_in(&node->block, NULL, is);
}
static const Word *said_in(const List *lines, const Line **where, bool is(const Word *)) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        const Word *found = said_in_node(s->node, is);
        if (found && where) *where = s->line;
        if (found || (found = said_in(&s->block, where, is))) return found;
    }
    return NULL;
}
static void result_placed(Node *node, int at) { /* shared names of the line come after it */
    if (node->what == VARIABLE && node->variable >= at) node->variable++;
    if (node->what == CALL && node->word->is_result) *node = (Node){.what = VARIABLE, .variable = at, .text = phrase_text(node->word, 0), .id = node->id, .from = node->from, .to = node->to};
    for (int i = 0; i < node->length; i++) result_placed(node->at[i], at);
}

/* the body of a word, or of the program when `word` is NULL */
static void read_one(Program *program, Word *word, Body *body) {
    for (int n = 0; word && n < word->takes; n++) push(&body->scope.names, (void *)word->names[n]);
    body->scope.parameters = word ? word->takes : 0;
    body->first = node_count() + 1;
    Hook hook = {.program = program, .line = word ? word->line : NULL, .word = word, .lines = word ? &word->line->below : &program->main, .scope = &body->scope};
    if (word && word->unwritten) fail(word->line, "this word runs while compiling before its body is written: its language writes it when the whole file is read. Put the word in a file of its own");
    bool own = word && !(word->promise_of && word->promise_of->does == CCODE); /* what a word in C says of itself is read as the program's lines are */
    void (*read)(Hook *) = own ? word->read : program->read_lines, (*done)(Hook *) = own ? word->done : program->done_lines;
    if (!read && own) fail(word->line, "no language reads the body of this word: its language needs `hook read`");
    for (size_t i = 0; !read && !word && i < hook.lines->length; i++) if (((Line *)hook.lines->at[i])->source == program->top) no_reader(hook.lines->at[i]);
    if (!read && hook.lines->length) no_reader(hook.lines->at[0]);
    if (read) read(&hook), body->lines = hook.read; /* no lines need no reader */
    body->last = node_count();
    if (word && word->promise_of) { /* a need, or a line under `Proofs:` */
        const char *there = form("a line under `%s`", title_of(program));
        for (size_t n = 0; n < word->promise_of->needed.length; n++) if (word->promise_of->needed.at[n] == word) there = "a line further in than the body is no line of it: it is a flag, or";
        const Statement *s = body->lines.length == 1 ? body->lines.at[0] : NULL;
        const Node *node = s && !s->question && !s->block.length ? s->node : NULL;
        const Line *proof = word->line->below.at[0];
        if (node && node->what == CALL && node->naming) fail(proof, "`%s` gives a name a value, and %s asks something of the places, as `REST is less than 100` does", proof->text, there);
        if (!node || (node->what != CALL && node->what != VARIABLE)) fail(proof, "%s asks something of the places, as `REST is less than 100` does", there);
        Kinds given = 0;
        for (size_t v = 0; node->what == CALL && node->word->does == CCODE && v < node->word->versions.length; v++) {
            const Version *version = node->word->versions.at[v];
            given |= version->gives && !version->gives_places ? gives(version) : BOOL;
        }
        if (given && !(given & BOOL)) fail(proof, "%s asks something of the places, as `REST is less than 100` does: this is not a question", there);
    }
    const Line *where = word ? word->line : NULL;
    const Word *result = said_in(&body->lines, &where, is_result), *end = said_in(&body->lines, &where, is_end);
    if (end && !(word && word->promise_of))
        fail(where, "`%s` is when a word is done, so it is said only under its `%s`, as `QUESTION when %s`", phrase_text(end, 0), title_of(program), phrase_text(end, 0));
    if (result && !(word && word->promise_of)) fail(where, "`%s` is what the word around it gives, so it is said only under its `%s`", phrase_text(result, 0), title_of(program));
    if (result) {
        if (word->takes == 8) fail(where, "a word with 8 places promises nothing of `%s`", phrase_text(result, 0));
        result_placed(((Statement *)body->lines.at[0])->node, word->takes);
        List names = {0}, globals = {0};
        for (size_t n = 0; n <= body->scope.names.length; n++) {
            size_t from = n > (size_t)word->takes ? n - 1 : n;
            push(&names, n == (size_t)word->takes ? (void *)phrase_text(result, 0) : body->scope.names.at[from]);
            push(&globals, n == (size_t)word->takes ? NULL : global_of(&body->scope, from));
        }
        word->names[word->takes++] = phrase_text(result, 0), word->about_result = true;
        body->scope.names = names, body->scope.globals = globals, body->scope.parameters++;
    }
    hook.body = body;
    if (done) done(&hook);
}

/* the later places of a call that its deciding place leaves out: its answer is known while
 * compiling, yes keeps only the first later place, no only the second */
unsigned unchosen_places(const Instance *instance, const Node *node) {
    int d = decides_place(node->word);
    if (d < 0) return 0;
    Answer answer = answered(instance, node->at[d]);
    if (answer != YES && answer != NO && answer != NOT_YET) return 0;
    unsigned later = later_places(node->word), out = 0;
    int seen = 0;
    for (int n = 0; n < node->word->takes; n++) {
        if (!(later & 1u << n)) continue;
        bool kept = answer == YES ? seen == 0 : answer == NO ? seen == 1 : false;
        if (!kept) out |= 1u << n;
        seen++;
    }
    return out;
}
static Kinds given_back(const Word *word, const Kinds *given) {
    Kinds result = 0;
    unsigned later = later_places(word);
    int decides = decides_place(word);
    for (size_t k = 0; k < word->versions.length; k++) {
        const Version *version = word->versions.at[k];
        bool can = true, sure = true;
        for (int n = 0; n < word->takes; n++) {
            if (n == word->sets_name - 1) continue;
            if (later & 1u << n) { can &= takes_later(word, version, n, given[n]); continue; }
            Kinds accepted = n == decides ? ~(Kinds)0 : version->accepts[n]; /* a question takes any value's truth */
            can &= can_take(given[n], accepted);
            sure &= takes_all(given[n], accepted);
        }
        for (int n = 0; can && n < word->takes; n++) /* what the places it gives the value of give */
            if (version->gives_places & 1u << n) result |= given[n];
        if (can && version->adds) result |= LIST | ITEMS(BASE(listed(given[version->adds - 1])) & KINDS);
        else if (can && !version->gives_places) result |= gives(version);
        else if (can && version->gives) result |= gives(version);
        if (can && sure) break;
    }
    return result;
}

static bool node_reaches_def(Program *program, const Node *node) {
    if (!node) return false;
    if (node->what == CALL && node->word->does == TREE && !thin(program, node->word)) return true;
    for (int i = 0; i < node->length; i++)
        if (node_reaches_def(program, node->at[i])) return true;
    return reaches_def(program, &node->block);
}
bool reaches_def(Program *program, const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        if (node_reaches_def(program, s->node) || reaches_def(program, &s->block)) return true;
    }
    return false;
}
/* Such a word cannot call itself, and its C words pick a version as they run, as a C word that
 * takes any value does: one function for all the kinds it is given costs no more than one for
 * each, and saves the caller a choice by the tags. A word it calls may be one too: a word that is
 * still being worked out is not, so words that call each other are not. */
bool thin(Program *program, Word *word) {
    if (word->does != TREE || word->thinness == 1 || word->thinness == 3) return false;
    if (word->thinness == 2) return true;
    if (!word->body) read_one(program, word, word->body = take(sizeof(Body)));
    word->thinness = 1;
    word->thinness = reaches_def(program, &word->body->lines) ? 3 : 2;
    return word->thinness == 2;
}

/* Each kind a place can be, alone: a list keeps the kinds of its items */
int combinations(const Kinds *given, int count) {
    int total = 1;
    for (int n = 0; n < count && total <= MOST; n++) total *= __builtin_popcount(BASE(given[n]));
    return total;
}
void combination(const Kinds *given, int count, int n, Kinds *one) {
    for (int a = 0; a < count; a++) {
        Kinds base = BASE(given[a]);
        int choices = __builtin_popcount(base), pick = n % choices;
        n /= choices;
        while (pick--) base &= base - 1;
        one[a] = base & -base;
        if (one[a] == LIST) one[a] |= given[a] & ITEMS(KINDS);
    }
}

/* A def is made once for each kind its places can be. A place given lists alone whose items can
 * be of more than one kind is made once more for each of those that a list keeps bare, told
 * apart as the program runs; the rest is a list of any of them. A thin def, which is one
 * function for any kinds, is split by those lists alone. */
int choices(Program *program, Word *word, const Kinds *given, Choices *out) {
    bool one = thin(program, word);
    int total = 1;
    for (int n = 0; n < word->takes; n++) {
        Kinds kinds = given[n], items = ITEMS_OF(kinds), split = kinds & LIST && !(BASE(kinds) & ~LIST) ? items & ONE_KIND : 0;
        if (items == split && __builtin_popcount(split) == 1) split = 0; /* a list of one kind already */
        out->split[n] = split;
        out->count[n] = 0;
        if (changed_places(word) & 1u << n) { /* the caller's name itself, held as the caller holds it */
            out->split[n] = 0;
            out->at[n][out->count[n]++] = kinds;
            continue;
        }
        for (Kinds k = split; k; k &= k - 1) out->at[n][out->count[n]++] = LIST | ITEMS(k & -k);
        if (one) out->at[n][out->count[n]++] = kinds;
        else
            for (Kinds base = BASE(kinds); base; base &= base - 1)
                out->at[n][out->count[n]++] = (base & -base) == LIST ? LIST | ITEMS(items) : base & -base;
        if (total <= MOST) total *= out->count[n];
    }
    return total;
}
void choice(const Choices *choices, int count, int n, Kinds *one) {
    for (int a = 0; a < count; a++) {
        one[a] = choices->at[a][n % choices->count[a]];
        n /= choices->count[a];
    }
}

static Instance **made_at(Types *types, const Word *word, const Kinds *given) {
    size_t at = (uintptr_t)word >> 4;
    for (int n = 0; n < word->takes; n++) at = at * 31 + given[n];
    return &types->made[(at ^ at >> 8) % (sizeof types->made / sizeof *types->made)];
}
Instance *instance_for(Types *types, Word *word, const Kinds *given) {
    Instance **made = made_at(types, word, given);
    for (Instance *instance = *made; instance; instance = instance->next)
        if (instance->word == word && !memcmp(instance->given, given, word->takes * sizeof *given)) return instance;
    Instance *instance = take(sizeof *instance);
    if (!word->body) read_one(types->program, word, word->body = take(sizeof(Body)));
    instance->word = word, instance->body = word->body, instance->number = types->instances.length;
    instance->given = take(word->takes * sizeof *given);
    memcpy(instance->given, given, word->takes * sizeof *given);
    instance->variables = take(word->body->scope.names.length * sizeof(Kinds));
    memcpy(instance->variables, given, word->takes * sizeof *given);
    instance->nodes = take((word->body->last - word->body->first + 1) * sizeof(Kinds));
    instance->next = *made_at(types, word, given), *made_at(types, word, given) = instance; /* reading the body may have made others */
    push(&types->instances, instance);
    types->changed = true;
    return instance;
}

static Program *reading; /* the program whose bodies are read */
bool in_app(const Program *program, const Word *word) {
    return program->top && word->line->source && package_of(word->line->source->path) == package_of(program->top->path);
}
/* the lines of a word: a library's are read when they are first asked for. While compiling, only what was called has any */
Body *body_of(Word *word) {
    if (word->does == TREE && !word->body && reading && !reading->reached_only && !is_template(word)) read_one(reading, word, word->body = take(sizeof(Body)));
    return word->body;
}
Word *promise_read(Program *program, Word *asked) {
    if (!asked->body) read_one(program, asked, asked->body = take(sizeof(Body)));
    return asked;
}
Kinds called(Types *types, Word *word, const Kinds *given) {
    Choices each;
    Kinds one[8], kinds = 0;
    int all = choices(types->program, word, given, &each);
    for (int c = 0; c < (all <= MOST ? all : 1); c++) {
        if (all <= MOST) choice(&each, word->takes, c, one);
        else for (int n = 0; n < word->takes; n++) one[n] = ANY;
        kinds |= instance_for(types, word, one)->result;
    }
    return kinds;
}

Kinds kinds_of(const Instance *instance, const Node *node) {
    int n = node->id - instance->body->first;
    return n >= 0 && node->id <= instance->body->last ? instance->nodes[n] : 0;
}
static void more(Types *types, Kinds *into, Kinds kinds) {
    if (kinds & ~*into) *into |= kinds, types->changed = true;
}
Kinds listed(Kinds kinds) {
    if (!(kinds & AS_READ)) return kinds;
    return (kinds & ~AS_READ) | LIST | (kinds & RANGE ? ITEMS(INT) : 0) | (kinds & STREAM ? ITEMS(TEXT) : 0);
}

static Kinds statements(Types *types, Instance *instance, List *lines, Kinds result);
/* Only questions made of questions about names and written values are answered: they do
 * nothing but answer, so leaving them out of the app changes nothing. */
Answer answered(const Instance *instance, const Node *node) {
    if (node->what != CALL || node->word->answers == ASKS_NOTHING) return NOT_ASKED;
    const Word *word = node->word;
    if (word->answers == ASKS_KIND) {
        const Node *about = node->at[0];
        if (about->what != VARIABLE && about->what != INTEGER && about->what != REAL && about->what != STRING_VALUE) return NOT_ASKED;
        Kinds kinds = BASE(instance->nodes[about->id - instance->body->first]);
        return !kinds ? NOT_YET : !(kinds & ~word->asks) ? YES : !(kinds & word->asks) ? NO : AT_RUN;
    }
    Answer a = answered(instance, node->at[0]);
    if (word->answers == ASKS_NOT) return a == YES ? NO : a == NO ? YES : a;
    Answer b = answered(instance, node->at[1]), settles = word->answers == ASKS_AND ? NO : YES;
    if (a == NOT_ASKED || b == NOT_ASKED) return NOT_ASKED;
    if (a == settles || b == settles) return settles;
    if (a == NOT_YET || b == NOT_YET) return NOT_YET;
    return a == AT_RUN || b == AT_RUN ? AT_RUN : a;
}

/* whether NODE surely ends its body: `finish`, or a word that ends when its question holds, or one whose deciding answer is known and keeps
 * a place that surely ends (`finish with 1 when PLACE is a whole number`, given a whole number) */
bool surely_ends(const Instance *instance, const Node *node) {
    if (!node || node->what != CALL) return false;
    int d = decides_place(node->word);
    if (d >= 0 && answered(instance, node->at[d]) != YES) return false; /* it may not end, or a no keeps its lines apart */
    if (node->word->ends) return true;
    if (d < 0) return false;
    unsigned later = later_places(node->word);
    for (int n = 0; n < node->word->takes; n++)
        if (later & 1u << n) return surely_ends(instance, node->at[n]); /* the place a yes keeps */
    return false;
}

/* What is put in a list widens the kinds of its items, at each use. What a word gives back can
 * be what it was given, so what goes in that goes in those. */
static Kinds kinds_here(Instance *instance, const Node *node) { return node->what == VARIABLE ? *variable(instance, node->variable) : kinds_of(instance, node); }
static void add_items(Types *types, Instance *instance, const Node *node, Kinds items) {
    if (!items || !(kinds_here(instance, node) & LIST)) return;
    if (node->what == VARIABLE) {
        more(types, variable(instance, node->variable), ITEMS(items));
        Word *self = instance->word; /* a def's own place: the list is its caller's */
        if (self && node->variable < self->takes && items & ~self->puts_in[node->variable]) self->puts_in[node->variable] |= items, types->changed = true;
    } else if (node->what == CALL)
        for (int n = 0; n < node->word->takes; n++) add_items(types, instance, node->at[n], items);
}
/* A C word puts in a list only what it keeps, and `for each` the item its lines set; a def puts
 * in the list given in a place what it puts in that place. */
static void put_in(Types *types, Instance *instance, Node *node, const Kinds *given) {
    Word *word = node->word;
    Kinds kept = 0;
    for (int n = 0; word->does == CCODE && n < word->takes; n++)
        if (word->keeps & 1u << n && given[n]) kept |= BASE(listed(given[n])) & KINDS;
    if (word->does == CCODE && word->sets_name && node->naming) {
        int named = node->at[node->naming - 1]->variable;
        for (int n = 0; n < word->takes; n++)
            if (block_places(word) & 1u << n && sets(&node->at[n]->block, named)) kept |= BASE(*variable(instance, named)) & KINDS;
    }
    for (int n = 0; n < word->takes; n++) {
        if (n == node->naming - 1 || n == word->set_from || (word->does == CCODE && word->keeps & 1u << n)) continue;
        add_items(types, instance, node->at[n], word->does == TREE ? word->puts_in[n] : kept);
    }
}

/* whether these lines set the name */
bool node_sets(Node *node, int number) {
    if (!node) return false;
    if (node->what == CALL && node->naming && node->at[node->naming - 1]->variable == number) return true;
    for (int n = 0; node->what == CALL && n < node->word->takes; n++) /* a def that changes the name given to it */
        if (changed_places(node->word) & 1u << n && node->at[n]->what == VARIABLE && node->at[n]->variable == number) return true;
    for (int i = 0; i < node->length; i++)
        if (node_sets(node->at[i], number)) return true;
    return sets(&node->block, number);
}
bool sets(List *statements, int number) {
    for (size_t i = 0; i < statements->length; i++) {
        Statement *s = statements->at[i];
        if (node_sets(s->node, number) || sets(&s->block, number)) return true;
    }
    return false;
}

static Kinds expression(Types *types, Instance *instance, Node *node, bool ranges) {
    Kinds kinds = 0, given[8];
    switch (node->what) {
    case INTEGER: kinds = INT; break;
    case REAL: kinds = FLOAT; break;
    case STRING_VALUE: kinds = TEXT; break;
    case VARIABLE: kinds = *variable(instance, node->variable); break;
    case LIST_VALUE:
        for (int i = 0; i < node->length; i++) expression(types, instance, node->at[i], false);
        kinds = LIST;
        for (int i = 0; i < node->length; i++) kinds |= ITEMS(BASE(listed(kinds_of(instance, node->at[i]))) & KINDS);
        break;
    case BLOCK:
        statements(types, instance, &node->block, 0);
        kinds = NOTHING;
        break;
    case CALL: {
        Word *word = node->word;
        bool reached = true;
        unsigned later = later_places(word);
        for (int n = 0; n < word->takes; n++) {
            if (later & 1u << n) continue; /* below, once what the others give is known */
            given[n] = n == node->naming - 1 ? TEXT : expression(types, instance, node->at[n], takes_as_read(word, n));
            reached &= given[n] != 0;
        }
        unsigned skipped = unchosen_places(instance, node); /* asked once the question's kinds are known */
        for (int n = 0; n < word->takes; n++) /* a place the deciding answer leaves out is never worked out */
            if (later & 1u << n) given[n] = skipped & 1u << n ? 0 : expression(types, instance, node->at[n], false);
        if (!reached) break;
        put_in(types, instance, node, given);
        if (word->sets_name && node->naming) { /* its C sets the name: to a place's value, or as its version says */
            more(types, variable(instance, node->at[node->naming - 1]->variable), word->set_from >= 0 ? given[word->set_from] : set_kinds(word, given));
            kinds = given_back(word, given); /* it may give a value too */
            break;
        }
        if (word->ends) { /* what its later places give is what the word it ends gives */
            for (int n = 0; n < word->takes; n++)
                if (later & 1u << n && given[n] && instance != types->instances.at[0] && !(node->at[n]->what == CALL && node->at[n]->word->stops)) more(types, &instance->result, listed(given[n]));
            kinds = NOTHING;
            break;
        }
        if (word->does == CCODE) kinds = given_back(word, given);
        else {
            for (size_t p = 0; p < needs_asked(word)->length; p++) called(types, promise_read(types->program, word->needed.at[p]), given);
            Choices each;
            int all = choices(types->program, word, given, &each);
            unsigned changed = changed_places(word);
            if (all <= MOST)
                for (int c = 0; c < all; c++) {
                    Kinds one[8];
                    choice(&each, word->takes, c, one);
                    Instance *to = instance_for(types, word, one);
                    kinds |= to->result;
                    for (int n = 0; n < word->takes; n++) /* the name gets what the def sets its place to */
                        if (changed & 1u << n && node->at[n]->what == VARIABLE) more(types, variable(instance, node->at[n]->variable), to->variables[n]);
                }
            else {
                for (int n = 0; n < word->takes; n++) given[n] = ANY;
                Instance *to = instance_for(types, word, given);
                kinds = to->result;
                for (int n = 0; n < word->takes; n++)
                    if (changed & 1u << n && node->at[n]->what == VARIABLE) more(types, variable(instance, node->at[n]->variable), to->variables[n]);
            }
        }
        if (!ranges) kinds = listed(kinds);
        if (node->naming) {
            more(types, variable(instance, node->at[node->naming - 1]->variable), listed(kinds));
            kinds = NOTHING;
        }
        break;
    }
    }
    int n = node->id - instance->body->first;
    more(types, &instance->nodes[n], kinds);
    return instance->nodes[n];
}

/* what a body can give, going in with `result`: the value of the last line that has one */
Node *line_before(const Statement *s) {
    const Node *node = s->question ? s->node : NULL;
    return node && node->what == CALL && node->length && node->at[0] && node->at[0]->what == BLOCK && later_places(node->word) & ~block_places(node->word) & 1 ? node->at[0] : NULL;
}
static Kinds statements(Types *types, Instance *instance, List *lines, Kinds result) {
    for (size_t i = 0; i < lines->length; i++) {
        Statement *s = lines->at[i];
        Kinds kinds = expression(types, instance, s->node, false);
        if (line_before(s)) result |= statements(types, instance, &line_before(s)->block, result); /* what that line gives */
        if (s->question) result |= statements(types, instance, &s->block, result);
        else if (surely_ends(instance, s->node)) return 0; /* the lines below it never run */
        else if (!(kinds & NOTHING)) result = kinds; /* 0: not known yet, as a word called for the first time */
        else result |= kinds & ~NOTHING;
    }
    return result;
}

/* whether a line says a value, itself or in the lines under its question */
static bool says_value(const Instance *instance, const Statement *s) {
    if (!s->question) return kinds_of(instance, s->node) & ~NOTHING;
    for (size_t i = 0; i < s->block.length; i++) if (says_value(instance, s->block.at[i])) return true;
    return false;
}
/* a line that surely gives a value, itself or under its question; or NULL */
static const Statement *value_in(const Instance *instance, const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i], *under = s->question ? value_in(instance, &s->block) : NULL;
        if (under) return under;
        Kinds kinds = s->question ? 0 : kinds_of(instance, s->node);
        if (kinds && !(kinds & NOTHING)) return s;
    }
    return NULL;
}
/* The value said last is what a word gives, so one before it in the same block is lost; and so is one in the lines a
 * word holds, which are only done. IN_WORD: a value said last is given; in the program, each is said. */
static void none_lost(const Instance *instance, const List *lines, bool in_word) {
    const Statement *said = NULL;
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        none_lost(instance, &s->block, in_word);
        for (int n = 0; s->node && s->node->what == CALL && n < s->node->length; n++) {
            Node *held = s->node->at[n];
            if (!held) continue;
            none_lost(instance, &held->block, in_word);
            const Statement *lost = held->what == BLOCK && held != line_before(s) ? value_in(instance, &held->block) : NULL;
            if (lost) fail(lost->line, "nothing takes this value: what is under `%s` is done, and gives nothing. Say each value with its question, `;` between them, or do something with it", s->line->text);
        }
        if (!in_word || !says_value(instance, s)) continue;
        if (said) fail(said->line, "this value may be lost, as the sentence at line %d says another: put `;` between the two when only one of them holds, or end the word with this one", s->line->number);
        said = s;
    }
}

static bool speaks_of_the_kernel(const List *lines, const char *name) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        if (reaching(line->text, name) || speaks_of_the_kernel(&line->below, name)) return true;
    }
    return false;
}
bool is_template(const Word *word) { return word->written && speaks_of_the_kernel(&word->line->below, word->line->source->kernel); }

/* reads one word of the program, and no other */
void read_alone(Program *program, Word *word) {
    remember(&reading, sizeof reading);
    reading = program;
    if (word->does == TREE && !word->body && !is_template(word)) read_one(program, word, word->body = take(sizeof(Body)));
}
Body *read_all(Program *program) {
    remember(&reading, sizeof reading);
    reading = program;
    Body *main = take(sizeof(Body));
    /* every body is read first: the words', the program's, then those made while reading */
    for (size_t i = 0; i <= program->words.length + program->made.length; i++) {
        Word *word = i < program->words.length ? program->words.at[i] : i > program->words.length ? program->made.at[i - program->words.length - 1] : NULL;
        if (word && word->does != TREE) continue;
        if (word && i < program->words.length && is_template(word)) continue; /* only what is made of it is read */
        if (word && (program->reached_only || !in_app(program, word))) continue; /* read when first called */
        if (word && word->body) continue;
        read_one(program, word, word ? (word->body = take(sizeof(Body))) : main);
        for (size_t p = 0; word && p < promises(word)->length; p++) promise_read(program, word->promises.at[p]); /* what is wrong with one is said, used or not */
        for (size_t p = 0; word && p < needs_asked(word)->length; p++) promise_read(program, word->needed.at[p]);
    }
    return main;
}
/* ---- a word that can only call itself never ends. A word comes back when some way through it says only words that do; the others are left */
static bool may_leave(const List *lines);
static const Word *caught(const Node *node);
static bool leaves(const Node *node) {
    if (!node) return false;
    if (may_leave(&node->block)) return true;
    if (node->what == CALL && (node->word->stops || node->word->gives_up)) return true;
    if (node->what == CALL && node->word->ends) {
        bool held = false; /* `ping N when N > 3`: it would end with a value that never comes */
        for (int n = 0; n < node->length; n++) held |= caught(node->at[n]) != NULL;
        return !held;
    }
    for (int n = 0; n < node->length; n++) if (leaves(node->at[n])) return true;
    return false;
}
/* whether one of the lines may end the word, or give up */
static bool may_leave(const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        if (leaves(s->node) || may_leave(&s->block)) return true;
    }
    return false;
}
static const Word *caught_in(const List *lines, const Statement **where);
/* the word that NODE surely says and that is not known to come back; or NULL */
static const Word *caught(const Node *node) {
    if (!node) return NULL;
    if (node->what == BLOCK) { const Statement *any; return caught_in(&node->block, &any); }
    unsigned later = node->what == CALL ? later_places(node->word) : 0;
    const Word *found, *either = NULL;
    for (int n = 0; n < node->length; n++) if (!(later & 1u << n) && (found = caught(node->at[n]))) return found;
    if (node->what != CALL) return NULL;
    if (node->word->does == TREE && node->word->body && !node->word->comes_back) return node->word;
    if (decides_place(node->word) < 0 ? !node->word->ends || __builtin_popcount(later) != 1 : __builtin_popcount(later) != 2) return NULL;
    for (int n = 0; n < node->length; n++) /* what it surely ends with, `otherwise RULE.`; or one of the two is worked out, `VALUE if QUESTION otherwise OTHER` */
        if (later & 1u << n) { if (!(found = caught(node->at[n]))) return NULL; if (!either) either = found; }
    return either;
}
static const Word *caught_in(const List *lines, const Statement **where) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = *where = lines->at[i];
        if (leaves(s->node) || may_leave(&s->block)) return NULL;
        const Word *found = caught(s->node);
        if (found) return found;
    }
    return NULL;
}
/* whether one of the lines gives up, or says a word that may: ending on purpose is no mistake */
static bool gives_up_in(const List *lines);
static bool gives_up(const Node *node) {
    if (!node) return false;
    if (gives_up_in(&node->block) || (node->what == CALL && (node->word->stops || node->word->gives_up))) return true;
    for (int n = 0; n < node->length; n++) if (gives_up(node->at[n])) return true;
    return false;
}
static bool gives_up_in(const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        if (gives_up(s->node) || gives_up_in(&s->block)) return true;
    }
    return false;
}
static void all_come_back(const Program *program) {
    List left = {0};
    for (size_t i = 0; i < program->words.length + program->made.length; i++) {
        Word *word = i < program->words.length ? program->words.at[i] : program->made.at[i - program->words.length];
        if (word->does == TREE && word->body && !word->promise_of) word->comes_back = word->gives_up = false, push(&left, word);
    }
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 0; i < left.length; i++) {
            Word *word = left.at[i];
            if (!word->gives_up && gives_up_in(&word->body->lines)) word->gives_up = more = true;
        }
    }
    const Statement *where;
    for (bool more = true; more;) {
        List caught_still = {0};
        for (size_t i = 0; i < left.length; i++) {
            Word *word = left.at[i];
            if (caught_in(&word->body->lines, &where)) push(&caught_still, word);
            else word->comes_back = true;
        }
        more = caught_still.length < left.length, left = caught_still;
    }
    for (size_t i = 0; i < left.length; i++) {
        const Word *word = left.at[i], *first = caught_in(&word->body->lines, &where), *next = first;
        const Statement *said = where;
        for (size_t steps = 0; next != word && steps < left.length; steps++) next = caught_in(&next->body->lines, &where);
        if (next != word) continue; /* it says one that never ends: that one is what is wrong */
        const char *phrase = phrase_text(word, 0);
        if (first == word) fail(said->line, "`%s` never ends: every way through it says `%s` again. Give it one that does not", phrase, phrase);
        fail(said->line, "`%s` never ends: every way through it says `%s`, which says `%s` again. Give one of them a way that does not", phrase, phrase_text(first, 0), phrase);
    }
}
Types *work_out(Program *program) {
    Types *types = take(sizeof *types);
    types->program = program;
    Instance *main = take(sizeof *main);
    main->body = read_all(program);
    main->variables = take(main->body->scope.names.length * sizeof(Kinds));
    main->nodes = take((main->body->last - main->body->first + 1) * sizeof(Kinds));
    push(&types->instances, main);
    do {
        types->changed = false;
        for (size_t i = 0; i < types->instances.length; i++) { /* it grows as calls are found */
            Instance *instance = types->instances.at[i];
            Kinds result = statements(types, instance, &instance->body->lines, i ? NOTHING : 0);
            if (!i) continue;
            more(types, &instance->result, result);
        }
    } while (types->changed);
    all_come_back(program);
    for (size_t i = 0; i < types->instances.length; i++) {
        const Instance *instance = types->instances.at[i];
        const Source *source = i ? instance->word->line->source : program->top;
        if (source && source->sentences) none_lost(instance, &instance->body->lines, i); /* what runs while compiling has no top */
    }
    return types;
}

static const char *named(Kinds kinds) {
    static const char *names[] = {"nothing", "bool", "int", "float", "text", "list", "table", "range", "stream"};
    Text out = {0};
    if (!kinds) return "never reached";
    if (kinds == ANY) return "any value";
    for (int k = 0; k < 9; k++)
        if (kinds & (NOTHING << k)) add(&out, "%s%s", out.length ? " or " : "", names[k]);
    return out.at;
}
char *report(const Types *types) {
    Text out = {0};
    for (size_t i = 0; i < types->instances.length; i++) {
        Instance *instance = types->instances.at[i];
        Scope *scope = &instance->body->scope;
        if (!i) add(&out, "the program\n");
        else { /* its phrase, with the kinds it is for */
            Tokens *pattern = instance->word->patterns.at[0];
            for (int t = 0, n; t < pattern->length; t++)
                if (is_slot(pattern->at[t].text, &n)) add(&out, "%s(%s)", t ? " " : "", named(instance->given[n]));
                else add(&out, "%s%s", t ? " " : "", pattern->at[t].text);
            add(&out, "  gives %s\n", instance->result ? named(instance->result) : "never");
        }
        for (size_t n = scope->parameters; n < scope->names.length; n++)
            add(&out, "    %s: %s\n", (char *)scope->names.at[n], named(*variable(instance, n)));
    }
    return out.at;
}
