/* Lines, and the values in them. */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include "lines.h"
#include "calls.h"
#include "in_place.h"

/* ---- values that are written, and names */
static Value whole_number(Writer *w, const Node *node) {
    errno = 0;
    long long n = strtoll(node->text, NULL, 10);
    if (errno) fail(w->line, "%s does not fit in 64 bits", node->text);
    return borrowed(n == INT64_MIN ? "INT64_MIN" : form("INT64_C(%lld)", n), INT);
}
static void must_be_set(Writer *w, const Node *node, bool plain) {
    int n = node->variable;
    const char *where = site(w), *name = quoted(node->text);
    if (w->frame.careful) add(&w->out, plain ? "if (!has%d) dl_never_set(%s, %s);\n" : "if (v%d.tag == DL_UNSET) dl_never_set(%s, %s);\n", n, where, name);
    else if (plain) add(&w->out, "if (!has%d) dl_error(%s, \"%%s is not set yet\", %s);\n", n, where, name);
    else add(&w->out, "dl_need(v%d, %s, %s);\n", n, where, name);
}
static Value variable(Writer *w, const Node *node) {
    int n = node->variable;
    Kinds kinds = variable_kinds(w, n);
    bool plain = is_plain(kinds), its_own = n >= scope_of(w)->parameters;
    if (its_own && !w->sure[n]) must_be_set(w, node, plain);
    const Global *global = global_of(scope_of(w), n);
    bool may_change = global && global->set_by_words && w->calls; /* by a word the line calls: the line holds on to what it read */
    if (may_change && !plain) return fresh(w, kinds, form("dl_keep(v%d)", n));
    bool moves = node->last && its_own && !global && !plain;
    return (Value){form("v%d", n), false, kinds, moves ? n + 1 : 0};
}
static Value list_of_values(Writer *w, const Node *node, Kinds kinds) {
    const Value list = fresh(w, kinds, "dl_of_list(dl_list_new())");
    for (int i = 0; i < node->length; i++) {
        const Value item = value_of(w, node->at[i]);
        add(&w->out, never_shared(item.kinds) ? "dl_list_add(%s.as.list, %s);\n" : "dl_list_add(%s.as.list, dl_kept(%s));\n", list.name, owned(w, item, ANY));
    }
    return list;
}

/* ---- what a word is given */
typedef enum { AS_A_LIST, AS_IT_COMES } Comes; /* a range or a stream: only `for each` sees one as it comes */
static Value value_that(Writer *w, Node *node, Comes comes);

/* the caller's name itself: the def sets it */
static Value name_given(Writer *w, const Node *node, int i) {
    Node *name = node->at[i];
    if (name->what != VARIABLE) fail(w->line, "`%s` changes %s: give it a name, not a value", phrase_text(node->word, 0), node->word->names[i]);
    release(w, value_of(w, name)); /* as a read: it is set before */
    return borrowed(form("&v%d", name->variable), variable_kinds(w, name->variable));
}
static Value value_given(Writer *w, const Node *node, int i, Answer answer) {
    const Word *word = node->word;
    bool names = i == node->naming - 1;
    if (has_bit(later_places(word), i)) return borrowed(NULL, ANY);                                                 /* worked out where its C uses it */
    if (i == decides_place(word) && (answer == YES || answer == NO)) return borrowed(answer == YES ? "true" : "false", BOOL); /* known while compiling */
    if (names && word->sets_name) return borrowed("0", INT);                                                       /* its C sets the name */
    if (has_bit(changed_places(word), i)) return name_given(w, node, i);
    if (names) return fixed_text(w, node->at[i]->text);
    return value_that(w, node->at[i], takes_as_read(word, i) ? AS_IT_COMES : AS_A_LIST);
}
/* A def that sets a name of the caller's may let go of what the name had, when that is more than a number or a truth: what else it is
 * given is held. */
static void hold_the_rest(Writer *w, const Word *word, Value *values) {
    unsigned changed = changed_places(word), later = later_places(word);
    bool lets_go = false;
    for (int i = 0; i < word->takes; i++) lets_go |= has_bit(changed, i) && !is_plain(values[i].kinds);
    for (int i = 0; lets_go && i < word->takes; i++) {
        bool held = has_bit(changed | later, i) || !values[i].name || values[i].owned || is_plain(values[i].kinds);
        if (!held) values[i] = fresh(w, values[i].kinds, form("dl_keep(%s)", values[i].name));
    }
}
/* false when no value ever gets there */
static bool give_values(Writer *w, const Node *node, Answer answer, Value *values) {
    bool reached = true;
    for (int i = 0; i < node->word->takes; i++) {
        values[i] = value_given(w, node, i, answer);
        reached &= values[i].kinds != 0;
    }
    hold_the_rest(w, node->word, values);
    return reached;
}

/* ---- a word */
/* whether a version of a machine gives a range or a stream: which one is chosen may be known only when it runs */
static bool may_give_read(const Word *word) {
    if (word->does == CCODE) each(const Version, version, &word->versions) if (version->gives && takes(version->gives) & AS_READ) return true;
    return false;
}
static Value listed_now(Writer *w, Value value) {
    gone(w, value.name);
    return fresh(w, listed(value.kinds), form("dl_listed(%s)", value.name));
}
static Value word_used(Writer *w, Node *node, Comes comes) {
    Word *word = node->word;
    Kinds kinds = kinds_of(w->instance, node);
    int decides = decides_place(word);
    Answer answer = decides >= 0 ? answered(w->instance, node->at[decides]) : AT_RUN;
    if (answer == NOT_YET) return kinds & ~NOTHING ? fresh(w, kinds, empty_of(kinds)) : no_value(); /* nothing ever gets here */
    bool in_program = w->instance == w->types->instances.at[0];
    if (word->ends && in_program) fail(w->line, "`%s` ends the word it is in, and gives that word's value, so it goes in a word", phrase_text(word, 0));

    Value values[8];
    if (!give_values(w, node, answer, values)) {
        add(&w->out, "dl_error(%s, \"the compiler mistook a kind\");\n", site(w));
        return never_there();
    }
    bool names = node->naming && !word->sets_name; /* a name gets what the word gives */
    int name = names ? named_by(node) : -1;
    Kinds wanted = names ? variable_kinds(w, name) : kinds;
    Value result = in_place_word(word) ? write_in_place(w, node, values, wanted)
                 : word->does == TREE ? call_word(w, node, values, wanted)
                 : call_machine(w, node, values, node->naming ? ANY : wanted);
    for (int i = 0; i < word->takes; i++) if (!has_bit(later_places(word), i)) release(w, values[i]);

    bool read = !is_plain(result.kinds) && (result.kinds & AS_READ || may_give_read(word));
    if (read && comes == AS_A_LIST) result = listed_now(w, result);
    if (!names) return result;
    set_name(w, name, result);
    return no_value();
}

static Value value_that(Writer *w, Node *node, Comes comes) {
    switch (node->what) {
    case INTEGER: return whole_number(w, node);
    case REAL: return borrowed(form("((double)%s)", node->text), FLOAT);
    case STRING_VALUE: return fixed_text(w, node->text);
    case VARIABLE: return variable(w, node);
    case LIST_VALUE: return list_of_values(w, node, kinds_of(w->instance, node));
    case BLOCK: write_lines(w, &node->block, 0); return no_value();
    case CALL: break;
    }
    return word_used(w, node, comes);
}
Value value_of(Writer *w, Node *node) { return value_that(w, node, AS_A_LIST); }

/* ---- lines */
/* whether a line calls a def-phrase word, or has lines below it */
static bool calls_def(const Node *node) {
    if (!node) return false;
    if (node->what == CALL && node->word->does == TREE) return true;
    for (int i = 0; i < node->length; i++) if (calls_def(node->at[i])) return true;
    each(const Statement, line, &node->block) if (calls_def(line->node) || line->block.length) return true;
    return false;
}
/* A name is surely set after a line whose word sets it: the kernel writes what the word gives into it, or the word's C starts with
 * SET(NAME, as `NAME is VALUE` does, so nothing in the C can skip it. Lines below a word may not run, so what they set is not sure
 * after them; nor is a name that C sets later on. A shared name is never moved, so once set it stays set. */
void surely_set(Writer *w, const Statement *line) {
    const Node *node = line->node;
    if (line->question || !node || named_by(node) < 0) return;
    bool may_skip = node->word->sets_name && !node->word->sets_first;
    if (!may_skip) w->sure[named_by(node)] = true;
}
static void write_question(Writer *w, const Statement *line, Value answer, Kinds result) {
    add(&w->out, "bool asked = %s;\n", truth_of(answer));
    release(w, answer);
    add(&w->out, "if (asked) {\n");
    write_lines(w, &line->block, result);
    add(&w->out, "}\n");
}
/* the value of a line is the body's, until a later line has one */
static void keep_as_result(Writer *w, Value value, Kinds result) {
    bool none = !value.kinds || value.kinds == NOTHING;
    if (!result || none) release(w, value);
    else if (!is_plain(result)) add(&w->out, "dl_answer(&result, %s);\n", owned(w, value, ANY));
    else if (!(value.kinds & NOTHING)) add(&w->out, "result = %s;\n", as_kinds(value, result));
    else {
        add(&w->out, "if (%s.tag != DL_NOTHING) result = %s;\n", value.name, as_kinds(value, result));
        release(w, value);
    }
}
static void write_line(Writer *w, const Statement *line, Kinds result) {
    w->line = line->line, w->root = line->node;
    w->calls = calls_def(line->node);
    w->gives = line_before(line) ? result : 0;
    add(&w->out, "{\n");
    const Value value = value_of(w, line->node);
    if (line->question) write_question(w, line, value, result);
    else keep_as_result(w, value, result);
    add(&w->out, "}\n");
}
void write_lines(Writer *w, const List *lines, Kinds result) {
    size_t names = scope_of(w)->names.length;
    bool *before = take(names + 1); /* what these lines set is not sure after them */
    memcpy(before, w->sure, names);
    each(const Statement, line, lines) {
        write_line(w, line, result);
        surely_set(w, line);
        if (!line->question && surely_ends(w->instance, line->node)) break; /* the lines below it never run */
    }
    memcpy(w->sure, before, names);
}
