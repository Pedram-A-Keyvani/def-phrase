/* Working out kinds. It knows nothing about particular words: a C word says what it
 * takes and gives in its `given` lines, and a def-phrase word is followed into its body,
 * once for each combination of kinds it is given. It repeats until nothing is new. */
#include "def-phrase.h"
#include <string.h>

Kinds takes(const char *kind) {
    static const struct { const char *name; Kinds kinds; } known[] = {{"value", ANY}, {"int", INT}, {"float", FLOAT}, {"bool", BOOL}, {"text", TEXT}, {"list", LIST}, {"table", TABLE}, {"range", RANGE}, {"stream", STREAM},
                                                                      {"list of int", INTS}, {"list of float", FLOATS}, {"list of text", TEXTS}, {"list of bool", BOOLS}};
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
static Kinds accepts(const char *given) {
    Kinds kinds = takes(given) | (strcmp(given, "value") ? 0 : AS_READ);
    return kinds & LIST ? kinds | ONE_KIND : kinds; /* `list` and `value` take a list of one kind too */
}
Kinds held_list(Kinds kinds) { return kinds & ONE_KIND ? (kinds & ~ONE_KIND) | LIST : kinds; }
int version_for(const Word *word, const Kinds *given, bool *certain) {
    for (size_t k = 0; k < word->versions.length; k++) {
        const Version *version = word->versions.at[k];
        bool can = true, sure = true;
        for (int n = 0; n < word->takes; n++) {
            if (later_places(word) & 1u << n || n == word->sets_name - 1) continue; /* worked out where the C uses it, or a name it sets */
            Kinds accepted = n == decides_place(word) ? ~(Kinds)0 : accepts(version->given[n]); /* a question takes any value's truth */
            can &= (given[n] & accepted) != 0;
            sure &= (given[n] & ~accepted) == 0;
        }
        if (can) {
            if (certain) *certain = sure;
            return k;
        }
    }
    return -1;
}
int sure_version(const Word *word, const Kinds *given) {
    for (size_t k = 0; k < word->versions.length; k++) {
        const Version *version = word->versions.at[k];
        bool sure = true;
        for (int n = 0; n < word->takes; n++) {
            if (later_places(word) & 1u << n || n == word->sets_name - 1 || n == decides_place(word)) continue;
            sure &= (given[n] & ~accepts(version->given[n])) == 0;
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
    for (int n = 0; n < word->takes; n++) each[n] = !n || later_places(word) & 1u << n || n == decides_place(word) ? INT : given[n];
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
int node_numbered(void) { return ++made; }
int node_count(void) { return made; }
Global *global_of(const Scope *scope, size_t n) {
    return n < scope->globals.length ? scope->globals.at[n] : NULL;
}
/* ---- how often each word is used, by its number; a word made for one use counts for its own */
static int *uses;
static void count_node(const Program *program, const Node *node) {
    if (!node) return;
    if (node->word && node->word->number >= 0 && (size_t)node->word->number < program->words.length) uses[node->word->number]++;
    for (int i = 0; i < node->length; i++) count_node(program, node->at[i]);
}
static void count_lines(const Program *program, const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *statement = statements->at[i];
        count_node(program, statement->node);
        count_lines(program, &statement->block);
        if (statement->node) count_lines(program, &statement->node->block);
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
    }
}

/* the body of a word, or of the program when `word` is NULL */
static void read_one(Program *program, Word *word, Body *body) {
    for (int n = 0; word && n < word->takes; n++) push(&body->scope.names, (void *)word->names[n]);
    body->scope.parameters = word ? word->takes : 0;
    body->first = node_count() + 1;
    Hook hook = {.program = program, .line = word ? word->line : NULL, .word = word, .lines = word ? &word->line->below : &program->main, .scope = &body->scope};
    void (*read)(Hook *) = word ? word->read : program->read_lines, (*done)(Hook *) = word ? word->done : program->done_lines;
    if (!read && word) fail(word->line, "no language reads the body of this word: its language needs `hook read`");
    if (!read && hook.lines->length) no_reader(hook.lines->at[0]);
    if (read) read(&hook), body->lines = hook.read; /* no lines need no reader */
    body->last = node_count();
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
    for (size_t k = 0; k < word->versions.length; k++) {
        const Version *version = word->versions.at[k];
        bool can = true, sure = true;
        for (int n = 0; n < word->takes; n++) {
            if (later_places(word) & 1u << n || n == word->sets_name - 1) continue;
            Kinds accepted = n == decides_place(word) ? ~(Kinds)0 : accepts(version->given[n]); /* a question takes any value's truth */
            can &= (given[n] & accepted) != 0;
            sure &= (given[n] & ~accepted) == 0;
        }
        for (int n = 0; can && n < word->takes; n++) /* `gives VALUE or OTHER`: what those places give */
            if (version->gives_places & 1u << n) result |= given[n];
        if (can && !version->gives_places) result |= gives(version);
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

/* A def is made once for each kind its places can be. A place given lists alone is made once
 * more for each kind of item a list can be all of, unless the def can change a list of that kind.
 * A thin def, which is one function for any kinds, is split by those lists alone: `each` holds
 * the kinds a place is split by, one function for each, and one more for the rest it is given. */
int choices(Program *program, Word *word, Kinds *given, Kinds *each) {
    bool one = thin(program, word);
    int total = 1;
    for (int n = 0; n < word->takes; n++) {
        Kinds wide = given[n] & LIST && !(given[n] & ~LISTS) ? given[n] | ONE_KIND : given[n]; /* given lists alone: a list of no known kind can be of any one kind */
        given[n] = (wide & ~word->changes[n]) | (wide & word->changes[n] ? LIST : 0); /* one the def can change is a list of any */
        each[n] = one ? given[n] & ONE_KIND : given[n];
        if (total <= MOST) total *= __builtin_popcount(each[n]) + (given[n] & ~each[n] ? 1 : 0);
    }
    return total;
}
void choice(const Kinds *given, const Kinds *each, int count, int n, Kinds *one) {
    for (int a = 0; a < count; a++) {
        Kinds rest = given[a] & ~each[a];
        int split = __builtin_popcount(each[a]), choices = split + (rest ? 1 : 0), pick = n % choices;
        n /= choices;
        if (pick == split) { one[a] = rest; continue; }
        Kinds left = each[a];
        while (pick--) left &= left - 1;
        one[a] = left & -left;
    }
}
int combinations(const Kinds *given, int count) {
    int total = 1;
    for (int n = 0; n < count && total <= MOST; n++) total *= __builtin_popcount(given[n]);
    return total;
}
void combination(const Kinds *given, int count, int n, Kinds *one) {
    for (int a = 0; a < count; a++) {
        int choices = __builtin_popcount(given[a]), pick = n % choices;
        n /= choices;
        Kinds left = given[a];
        while (pick--) left &= left - 1;
        one[a] = left & -left;
    }
}

Instance *instance_for(Types *types, Word *word, const Kinds *given) {
    for (size_t i = 1; i < types->instances.length; i++) {
        Instance *instance = types->instances.at[i];
        if (instance->word == word && !memcmp(instance->given, given, word->takes * sizeof *given)) return instance;
    }
    Instance *instance = take(sizeof *instance);
    if (!word->body) read_one(types->program, word, word->body = take(sizeof(Body)));
    instance->word = word, instance->body = word->body, instance->number = types->instances.length;
    instance->given = take(word->takes * sizeof *given);
    memcpy(instance->given, given, word->takes * sizeof *given);
    instance->variables = take(word->body->scope.names.length * sizeof(Kinds));
    memcpy(instance->variables, given, word->takes * sizeof *given);
    instance->nodes = take((word->body->last - word->body->first + 1) * sizeof(Kinds));
    push(&types->instances, instance);
    types->changed = true;
    return instance;
}

Kinds kinds_of(const Instance *instance, const Node *node) {
    int n = node->id - instance->body->first;
    return n >= 0 && node->id <= instance->body->last ? instance->nodes[n] : 0;
}
static void more(Types *types, Kinds *into, Kinds kinds) {
    if (kinds & ~*into) *into |= kinds, types->changed = true;
}
static Kinds listed(Kinds kinds) { return kinds & AS_READ ? (kinds & ~AS_READ) | LIST : kinds; }

static Kinds statements(Types *types, Instance *instance, List *lines, Kinds result);
/* Only questions made of questions about names and written values are answered: they do
 * nothing but answer, so leaving them out of the app changes nothing. */
Answer answered(const Instance *instance, const Node *node) {
    if (node->what != CALL || node->word->answers == ASKS_NOTHING) return NOT_ASKED;
    const Word *word = node->word;
    if (word->answers == ASKS_KIND) {
        const Node *about = node->at[0];
        if (about->what != VARIABLE && about->what != INTEGER && about->what != REAL && about->what != STRING_VALUE) return NOT_ASKED;
        Kinds kinds = instance->nodes[about->id - instance->body->first];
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

/* The item kind a list of one kind holds */
static Kinds item_of(Kinds list) { return list == INTS ? INT : list == FLOATS ? FLOAT : list == TEXTS ? TEXT : BOOL; }
/* Whether a call can change the list it is given in place N. A copy is not that list: a name set
 * to it or a value kept are copies. A def changes it as its own place says, and one whose result
 * can be a list may give it back. A C word given it as `list of KIND` leaves a list of that kind,
 * unless it puts back a name set to something else; any other C word given a list may change it. */
static bool can_change(Types *types, Instance *instance, Node *node, int n, const Kinds *given) {
    Word *word = node->word;
    if (word->does == TREE) {
        Kinds copy[8], each[8];
        memcpy(copy, given, word->takes * sizeof *copy);
        if (word->changes[n] & given[n] || choices(types->program, word, copy, each) > MOST) return true;
        Kinds result = 0;
        for (size_t i = 1; i < types->instances.length; i++)
            if (((Instance *)types->instances.at[i])->word == word) result |= ((Instance *)types->instances.at[i])->result;
        return (result & LISTS) != 0;
    }
    if (later_places(word) & 1u << n) return true; /* worked out where the C uses it */
    if (word->keeps & 1u << n || n == word->set_from || n == node->naming - 1) return false;
    bool certain = false;
    int v = version_for(word, given, &certain);
    if (v < 0) return false; /* never called */
    const Version *version = word->versions.at[v];
    if (!certain || strncmp(version->given[n], "list of ", 8)) return (accepts(version->given[n]) & LISTS) != 0;
    if (word->sets_name && node->naming) /* the name may be put back in the list */
        return (*variable(instance, node->at[node->naming - 1]->variable) & ~item_of(takes(version->given[n]))) != 0;
    return false;
}
/* A def made for a list of one kind holds only while nothing in it can change that list: once
 * something can, the place is a list of any kinds, and the kinds are worked out again. */
static void watch_lists(Types *types, Instance *instance, Node *node, const Kinds *given) {
    Word *self = instance->word;
    if (!self) return;
    for (int n = 0; n < node->word->takes; n++) {
        const Node *arg = node->at[n];
        if (arg->what != VARIABLE || arg->variable >= self->takes || !(instance->given[arg->variable] & ONE_KIND)) continue;
        Kinds kind = instance->given[arg->variable] & ONE_KIND;
        if (self->changes[arg->variable] & kind || !can_change(types, instance, node, n, given)) continue;
        self->changes[arg->variable] |= kind;
        types->again = true;
    }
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
        watch_lists(types, instance, node, given);
        if (word->sets_name && node->naming) { /* its C sets the name: to a place's value, or as its version says */
            more(types, variable(instance, node->at[node->naming - 1]->variable), held_list(word->set_from >= 0 ? given[word->set_from] : set_kinds(word, given)));
            kinds = NOTHING;
            break;
        }
        if (word->ends) { /* what its later places give is what the word it ends gives */
            for (int n = 0; n < word->takes; n++)
                if (later & 1u << n && given[n] && instance != types->instances.at[0]) more(types, &instance->result, held_list(listed(given[n])));
            kinds = NOTHING;
            break;
        }
        if (word->does == CCODE) kinds = given_back(word, given);
        else {
            Kinds each[8];
            int all = choices(types->program, word, given, each);
            if (all <= MOST)
                for (int c = 0; c < all; c++) {
                    Kinds one[8];
                    choice(given, each, word->takes, c, one);
                    kinds |= instance_for(types, word, one)->result;
                }
            else {
                for (int n = 0; n < word->takes; n++) given[n] = ANY;
                kinds = instance_for(types, word, given)->result;
            }
        }
        if (!ranges) kinds = listed(kinds);
        if (node->naming) {
            more(types, variable(instance, node->at[node->naming - 1]->variable), held_list(listed(kinds)));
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
static Kinds statements(Types *types, Instance *instance, List *lines, Kinds result) {
    for (size_t i = 0; i < lines->length; i++) {
        Statement *s = lines->at[i];
        Kinds kinds = expression(types, instance, s->node, false);
        if (s->question) result |= statements(types, instance, &s->block, result);
        else if (!(kinds & NOTHING) && kinds) result = kinds;
        else result |= kinds & ~NOTHING;
    }
    return result;
}

static bool speaks_of_the_kernel(const List *lines, const char *name) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        if (reaching(line->text, name) || speaks_of_the_kernel(&line->below, name)) return true;
    }
    return false;
}
bool is_template(const Word *word) { return word->written && speaks_of_the_kernel(&word->line->below, word->line->source->kernel); }

Body *read_all(Program *program) {
    Body *main = take(sizeof(Body));
    /* every body is read first: the words', the program's, then those made while reading */
    for (size_t i = 0; i <= program->words.length + program->made.length; i++) {
        Word *word = i < program->words.length ? program->words.at[i] : i > program->words.length ? program->made.at[i - program->words.length - 1] : NULL;
        if (word && word->does != TREE) continue;
        if (word && i < program->words.length && is_template(word)) continue; /* only what is made of it is read */
        if (word && program->reached_only) continue; /* read when first called */
        read_one(program, word, word ? (word->body = take(sizeof(Body))) : main);
    }
    return main;
}
Types *work_out(Program *program) {
    Types *types;
    do { /* again while a def is found to change a list it is given */
    types = take(sizeof *types);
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
            if (i) more(types, &instance->result, held_list(result));
        }
    } while (types->changed);
    } while (types->again);
    return types;
}

static const char *named(Kinds kinds) {
    static const char *names[] = {"nothing", "bool", "int", "float", "text", "list", "table", "range", "stream", "list of int", "list of float", "list of text", "list of bool"};
    Text out = {0};
    if (!kinds) return "never reached";
    if (kinds == ANY) return "any value";
    for (int k = 0; k < 13; k++)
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
