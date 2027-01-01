/* Using a word that is a function of C. A word of lines has a function for each of the kinds it is given: a call goes straight to the
 * one for the kinds, or chooses by the tags while the app runs. So does one of a machine with several versions. */
#include "calls.h"
#include "names.h"
#include "steps.h"

/* ---- which place an error shows */
/* of a library, or one a library's statement wrote for a line, as `the width of SIZE` for `a size has width` */
static bool is_of_library(const Word *word) {
    const Line *line = word->line;
    return in_library(line->source) || (line->words_of && in_library(line->words_of));
}
/* A library word that calls no def-phrase word, or only thin ones, cannot call itself, so its calls need no count of depth, and it
 * is handed the place that uses it: no cost while running. */
bool is_handed(Writer *w, const Instance *instance) {
    const Word *word = instance->word;
    return (word->promise_of || is_of_library(word)) && !reaches_def(w->program, &instance->body->lines);
}

/* ---- the function for the kinds */
typedef struct {
    Word *word;
    Choices each;  /* what each place can be in each function */
    int count;     /* how many functions there are to choose from: 1 when one takes anything */
    bool takes_any;
} Functions;

static Functions functions_for(Writer *w, Word *word, const Value *values) {
    Functions all = {.word = word};
    Kinds given[8];
    for (int n = 0; n < word->takes; n++) given[n] = values[n].kinds;
    all.count = choices(w->program, word, given, &all.each);
    all.takes_any = all.count > MOST;
    if (all.takes_any) all.count = 1;
    return all;
}
static Instance *function_at(Writer *w, const Functions *all, int c, Kinds *takes) {
    if (all->takes_any) for (int n = 0; n < all->word->takes; n++) takes[n] = ANY;
    else choice(&all->each, all->word->takes, c, takes);
    return instance_for(w->types, all->word, takes);
}
/* What is checked, as the app runs, to call the function for kinds ONE of a place. A list of one kind is known by its items, any
 * other one kind by its tag, and the rest of a list by not being of a kind of item that has a function of its own (SPLIT). */
static const char *test_for(const char *name, Kinds one, Kinds split) {
    Kinds items = ITEMS_OF(one);
    bool one_item = __builtin_popcount(items) == 1;
    if (BASE(one) == LIST && one_item && split & items) return form("dl_items(%s) == %s", name, in_c(items)->tag);
    Text test = {0};
    if (__builtin_popcount(BASE(one)) == 1) add(&test, "%s.tag == %s", name, in_c(one)->tag);
    if (one & LIST && split == ONE_KIND) add(&test, "%s!dl_items(%s)", test.length ? " && " : "", name);
    else if (one & LIST)
        for (Kinds rest = split; rest; rest &= rest - 1) add(&test, "%sdl_items(%s) != %s", test.length ? " && " : "", name, in_c(rest)->tag);
    return test.length ? test.at : "1";
}
/* the function that runs under a TRY is another: `f3c` */
static const char *name_under_try(const Writer *w, Instance *to) {
    if (!w->frame.careful) return "";
    to->careful = true;
    return "c";
}
/* the call of one function, its value in OUT; with several, when the tags are its kinds */
static void add_call(Writer *w, const Functions *all, int c, const Value *values, Value out, const char *handed) {
    const Word *word = all->word;
    Kinds takes[8];
    Instance *to = function_at(w, all, c, takes);
    Text test = {0}, given = {0};
    add(&given, "%s", handed ? handed : "");
    for (int n = 0; n < word->takes; n++) {
        const Value value = values[n];
        bool tested = !all->takes_any && all->each.count[n] > 1, its_name = has_bit(changed_places(word), n);
        if (tested) add(&test, "%s%s", test.length ? " && " : "", test_for(box(value.name, value.kinds), takes[n], all->each.split[n]));
        add(&given, "%s%s", given.length ? ", " : "", its_name ? value.name : as_kinds(value, takes[n]));
    }
    if (all->count > 1) add(&w->out, "%sif (%s) ", c ? "else " : "", test.at);
    add(&w->out, "{ %s got = f%d%s(%s); ", held_as(to->result), to->number, name_under_try(w, to), given.at);
    add(&w->out, "%s = %s; }\n", out.name, as_kinds(borrowed("got", to->result), out.kinds));
}
static Value call(Writer *w, Word *word, const Value *values, Kinds result, const char *where) {
    const Functions all = functions_for(w, word, values);
    const Value out = fresh(w, result, empty_of(result));
    Kinds first[8];
    bool handed = is_handed(w, function_at(w, &all, 0, first));
    if (!handed && is_of_library(word) && !in_library(w->line->source)) add(&w->out, "dl_user = %s;\n", where);
    if (!handed) add(&w->out, "dl_enter(%s);\n", where);
    for (int c = 0; c < all.count; c++) add_call(w, &all, c, values, out, handed ? where : NULL);
    if (all.count > 1) add(&w->out, "else dl_error(%s, \"the compiler mistook a kind\");\n", where);
    if (!handed) add(&w->out, "dl_leave();\n");
    if (!is_plain(result)) holds(w, out.name);
    return out;
}

/* ---- a word of lines, and what it needs */
/* C that asks NEED, a need of the word NODE calls, and stops here when it does not hold */
static void ask(Writer *w, const Node *node, Word *need, const Value *given, const char *where) {
    const Word *word = node->word;
    const Line *said = need->line->below.at[0];
    const Node *question = ((const Statement *)need->body->lines.at[0])->node;
    bool may_not_apply = question->what == CALL && rule_place(question->word) >= 0; /* `NEED when QUESTION` */

    Value values[8];
    Kinds kinds[8];
    for (int n = 0; n < word->takes; n++) {
        values[n] = given[n], kinds[n] = given[n].kinds;
        if (has_bit(changed_places(word), n)) values[n].name = form("v%d", node->at[n]->variable); /* the def is given where it is */
    }
    Kinds answer = called(w->types, need, kinds), other = may_not_apply ? NOTHING : 0;
    if ((answer | other) != (BOOL | other)) fail(said, "a line over the body is a flag, or asks something of the places, as `REST is less than 100` does: this is neither");

    Text names = {0}, are = {0}; /* of the places it asks about, for the error */
    int count = 0;
    for (int n = 0; n < need->takes; n++) {
        if (!in_node(question, n)) continue;
        add(&names, "%s%s", count ? ", " : "", quoted(need->names[n]));
        add(&are, "%s%s", count ? ", " : "", box(values[n].name, values[n].kinds));
        count++;
    }
    const char *holds_now = call(w, need, values, answer, where).name;
    const char *broken = may_not_apply ? form("%s.tag == DL_BOOL && !%s.as.i", holds_now, holds_now) : form("!%s", holds_now);
    add(&w->out, "if (__builtin_expect(%s, 0)) dl_broken(%s, %s, %d, (const char *const[]){%s}, (dl_value[]){%s});\n",
        broken, where, quoted(form("`%s` needs `%s`", phrase_text(word, 0), said->text)), count, count ? names.at : "0", count ? are.at : "dl_nothing()");
}
static bool is_shown(const Node *node, size_t need) { return need < 32 && has_bit(node->shown & ~node->unshown, need); }
Value call_word(Writer *w, Node *node, Value *values, Kinds result) {
    const char *where = site(w);
    const List *needs = &node->word->needed;
    for (size_t i = 0; i < needs->length; i++) if (!is_shown(node, i)) ask(w, node, needs->at[i], values, where);
    return call(w, node->word, values, result, where);
}

/* ---- a machine */
/* a value the C takes over: the line no longer drops it */
static const char *taken_over(Writer *w, Value *value) {
    const char *mine = owned(w, *value, ANY);
    value->owned = false, value->moves = 0;
    return mine;
}
static bool takes_over(const Word *word, int n) { return has_bit(word->keeps, n); }

/* the function that picks the version by the values */
static Value call_picker(Writer *w, const Word *word, Value *values, Kinds result) {
    Text given = {0};
    add(&given, "%s", site(w));
    for (int n = 0; n < word->takes; n++) add(&given, ", %s", takes_over(word, n) ? taken_over(w, &values[n]) : box(values[n].name, values[n].kinds));
    const Value got = fresh(w, ANY, form("word%d(%s)", word->c_number, given.at));
    return is_plain(result) ? fresh(w, result, as_kinds(got, result)) : (Value){got.name, true, result, 0};
}
/* what the C of a version gives, as a value */
static Value given_back(Writer *w, const Version *version, const char *made) {
    if (!version->gives) {
        add(&w->out, "%s;\n", made);
        return no_value();
    }
    Kinds back = takes(version->gives);
    if (back == RANGE) { /* it stays here, with the loop that goes through it */
        const char *here = form("r%d", w->next++);
        add(&w->out, "struct dl_span_object %s = %s;\n", here, made);
        made = form("(dl_value){DL_RANGE, {.range = &%s}}", here);
    } else if (back != ANY && !is_plain(back) && !(back & AS_READ)) made = form("%s(%s)", in_c(back)->boxed, made);
    bool as_read = back & AS_READ;
    Value got = fresh(w, as_read ? ANY : back, made);
    got.kinds = as_read ? back : gives(version);
    return got;
}
static Value call_version(Writer *w, const Word *word, int k, Value *values) {
    const Version *version = word->versions.at[k];
    Text given = {0};
    add(&given, "%s", site(w));
    for (int n = 0; n < word->takes; n++) {
        Kinds wanted = takes(version->given[n]);
        bool over = takes_over(word, n);
        add(&given, ", %s", over ? unboxed(taken_over(w, &values[n]), values[n].kinds, wanted) : as_given(values[n], wanted));
    }
    return given_back(w, version, form("word%d_%d(%s)", word->c_number, k, given.at));
}
Value call_machine(Writer *w, Node *node, Value *values, Kinds result) {
    const Word *word = node->word;
    Kinds given[8];
    for (int n = 0; n < word->takes; n++) given[n] = values[n].kinds;
    bool certain = false;
    int k = version_for(word, given, &certain);
    if (k < 0 || !certain) return call_picker(w, word, values, result);
    bool small = word->adds && given[0] == INT && given[1] == INT && is_small(w, node->at[0]) && is_small(w, node->at[1]);
    if (small) return fresh(w, INT, form("(%s %c %s)", values[0].name, word->adds, values[1].name)); /* C's own + or -, with no check */
    return call_version(w, word, k, values);
}
