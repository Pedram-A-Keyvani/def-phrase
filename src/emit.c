/* Writing C. Where a value can only be a whole number, a number or a truth, it is a
 * plain C one; anything else is a dl_value. A function borrows what it is given, and
 * what it gives is the caller's. */
#include "inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <ctype.h>

typedef struct { Program *program; Types *types; Instance *instance; Text out, fixed, setup; Line *line; int next, site, texts; bool through; bool calls; /* the line being written calls a def-phrase word */
                 List open; /* the lists that the loops being written hold */ const Node *root; /* the line's */ bool ends; /* a rule ends the word */
                 bool *sure; /* by name: set by a line before this one, in this block or one around it */
                 bool careful; List slots; size_t held; /* what is written runs under a TRY: where in its frame each value of its own is */
                 Text tries; /* the functions TRY made, */ Text trying; /* and their prototypes */ int trials;
                 bool apart; /* what is written is a function of its own, which TRY runs: ending the word is told to where the TRY is */
                 Kinds gives; /* what the line a question asks about gives its body, or 0 */
                 List held_true; /* of Held: what the questions before the line being written said */
                 unsigned long long proved; /* a bit for each promise about the result that each line giving a value so far proves */ } Writer;
typedef struct { const char *name; bool owned; Kinds kinds; int moves; /* the name n + 1 read for the last time, or 0 */ } Value;

static bool plain(Kinds kinds) { return kinds == INT || kinds == FLOAT || kinds == BOOL; }
static const char *held(Kinds kinds) { return kinds == INT ? "int64_t" : kinds == FLOAT ? "double" : kinds == BOOL ? "bool" : "dl_value"; }
static const char *empty(Kinds kinds) { return plain(kinds) ? "0" : "dl_nothing()"; }
static const char *tag_of(Kinds kind) {
    static const char *tags[] = {"DL_UNSET", "DL_NOTHING", "DL_BOOL", "DL_INT", "DL_FLOAT", "DL_TEXT", "DL_LIST", "DL_TABLE", "DL_RANGE", "DL_STREAM"};
    return tags[__builtin_ctz(kind)]; /* a list: whatever its items */
}
static const char *field(Kinds kind) { return kind == FLOAT ? "f" : kind == TEXT ? "text" : kind & LIST ? "list" : kind == TABLE ? "table" : "i"; }
/* lists are lists, whatever their items: no check of the tag between them */
static bool same_tag(Kinds have, Kinds want) { return BASE(have) == BASE(want); }
/* what dl_items tells for a list whose items are all of kind ITEM */
static const char *items_tag(Kinds item) { return item == INT ? "DL_INT" : item == FLOAT ? "DL_FLOAT" : item == TEXT ? "DL_TEXT" : "DL_BOOL"; }
static const char *box(const char *name, Kinds kinds) { return plain(kinds) ? form("dl_%s(%s)", kinds == INT ? "int" : kinds == FLOAT ? "float" : "bool", name) : name; }
/* `value` as a name of kinds `to` holds it; a kind worked out wrongly stops the program */
static const char *as(Value value, Kinds to) {
    if (plain(to)) return value.kinds == to ? value.name : form("dl_sure(%s, %s).as.%s", box(value.name, value.kinds), tag_of(to), field(to));
    return box(value.name, value.kinds);
}

static const char *quoted(const char *text) {
    char *out = take(4 * strlen(text) + 3), *end = out; /* a letter takes four at most: `\303` */
    *end++ = '"';
    for (const unsigned char *s = (const unsigned char *)text; *s; s++) {
        if (*s == '"' || *s == '\\') *end++ = '\\', *end++ = *s;
        else if (*s < 32 || *s >= 127 || *s == '?') end += sprintf(end, "\\%03o", *s);
        else *end++ = *s;
    }
    *end++ = '"', *end = 0;
    return out;
}
static bool in_library(Writer *w, const char *file) { (void)w; return in_package(file); }
static const char *site(Writer *w) {
    if (w->through) return "where"; /* an error is reported where this word is used */
    int n = w->site++;
    bool library = in_library(w, w->line->file);
    const char *read = library ? NULL : w->program->shown ? w->program->shown(w->program, w->line, w->root) : NULL;
    const Line *from = w->program->counted_from;
    int number = w->line->number - (from && from->source == w->line->source ? from->number : 0);
    add(&w->fixed, "static const dl_site site%d = {%s, %d, %s, %d, %s};\n", n, quoted(w->line->file), number, quoted(w->line->text), library, read ? quoted(read) : "0");
    return form("&site%d", n);
}
/* Under a TRY, what the C holds is in the frame too, for as long as it holds it: an error lets go
 * of it from there. `holds`: the value NAME (`t5`) holds something now; `gone`: another has it. */
static int slot_of(const char *name) {
    if (*name != 't' || !name[1] || name[1 + strspn(name + 1, "0123456789")]) return -1;
    return atoi(name + 1);
}
static const char *holding(Writer *w, const char *name) {
    int t = slot_of(name);
    if (!w->careful || t < 0) return "";
    while (w->slots.length <= (size_t)t) push(&w->slots, NULL);
    if (!w->slots.at[t]) w->slots.at[t] = (void *)(++w->held);
    return form("held[%zu] = %s;\n", (size_t)w->slots.at[t] - 1, name);
}
static void holds(Writer *w, const char *name) { add(&w->out, "%s", holding(w, name)); }
static void gone(Writer *w, const char *name) {
    int t = slot_of(name);
    if (w->careful && t >= 0 && (size_t)t < w->slots.length && w->slots.at[t]) add(&w->out, "held[%zu].tag = DL_UNSET;\n", (size_t)w->slots.at[t] - 1);
}
static Value fresh(Writer *w, Kinds kinds, const char *value) {
    const char *name = form("t%d", w->next++);
    add(&w->out, "%s %s = %s;\n", held(kinds), name, value);
    if (!plain(kinds)) holds(w, name);
    return (Value){name, !plain(kinds), kinds, 0};
}
static void release(Writer *w, Value v) { if (v.owned && !plain(v.kinds)) gone(w, v.name), add(&w->out, "dl_drop(%s);\n", v.name); }
/* a value of the caller's own, held as `to` is: at a name's last read, the name's own value */
static const char *owned(Writer *w, Value v, Kinds to) {
    if (v.moves && !plain(to)) {
        Value got = fresh(w, v.kinds, form("v%d", v.moves - 1));
        add(&w->out, "v%d = dl_unset();\n", v.moves - 1);
        gone(w, got.name);
        return as(got, to);
    }
    const char *converted = as(v, to);
    if (v.owned && !plain(to)) gone(w, v.name);
    if (plain(to) || plain(v.kinds) || v.owned) return converted;
    const char *mine = fresh(w, to, form("dl_keep(%s)", converted)).name;
    gone(w, mine);
    return mine;
}
static Value text(Writer *w, const char *written) {
    int n = w->texts++;
    add(&w->fixed, "__attribute__((used)) static dl_value text%d;\n", n);
    add(&w->setup, "text%d = dl_fixed(%s, %zu);\n", n, quoted(written), strlen(written));
    return (Value){form("text%d", n), false, TEXT, 0};
}

/* marks the shared names that a word's lines can set: a line that calls one must hold what it reads */
static void set_by(const Scope *scope, List *statements);
static void set_in(const Scope *scope, Node *node) {
    if (!node) return;
    if (node->what == CALL && node->naming) {
        Global *global = global_of(scope, node->at[node->naming - 1]->variable);
        if (global) global->set_by_words = true;
    }
    for (int i = 0; i < node->length; i++) set_in(scope, node->at[i]);
    set_by(scope, &node->block);
}
static void set_by(const Scope *scope, List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        Statement *s = statements->at[i];
        set_in(scope, s->node);
        set_by(scope, &s->block);
    }
}

static Kinds variable_kinds(Writer *w, int n) {
    Global *global = global_of(&w->instance->body->scope, n);
    return global ? global->kinds : w->instance->variables[n];
}
static Value emit(Writer *w, Node *node, bool ranges);
static void block(Writer *w, List *statements, Kinds result);
static void raw(Text *out, List *lines);

static void set(Writer *w, int n, Value value) { /* takes `value` over */
    Kinds kinds = variable_kinds(w, n);
    const char *new = as(value, kinds);
    if (value.owned) gone(w, value.name);
    if (plain(kinds)) add(&w->out, "v%d = %s; has%d = true;\n", n, new, n);
    else add(&w->out, "{ dl_value old = v%d; v%d = %s; dl_drop(old); }\n", n, n, new);
}
static const char *truth(Value v) { return plain(v.kinds) ? form("(%s != 0)", v.name) : form("dl_truth(%s)", v.name); }

/* whether a line calls a def-phrase word, or has lines below it */
static bool calls_def(const Node *node) {
    if (!node) return false;
    if (node->what == CALL && node->word->does == TREE) return true;
    for (int i = 0; i < node->length; i++)
        if (calls_def(node->at[i])) return true;
    for (size_t i = 0; i < node->block.length; i++)
        if (calls_def(((Statement *)node->block.at[i])->node) || ((Statement *)node->block.at[i])->block.length) return true;
    return false;
}
/* A library word that calls no def-phrase word, or only thin ones, cannot call itself, so its
 * calls need no count of depth, and it is handed the place that uses it: no cost while running. */
/* a word of a library, or one a library's statement wrote for a line, as `the width of SIZE` for `a size has width` */
static bool of_library(Writer *w, const Word *word) {
    return in_library(w, word->line->file) || (word->line->words_of && in_library(w, word->line->words_of->path));
}
static bool through(Writer *w, const Instance *instance) {
    if (!instance->word->promise_of && !of_library(w, instance->word)) return false;
    return !reaches_def(w->program, &instance->body->lines);
}

/* Moves. A name's list or table is copied when another name, a list or a table keeps it: each
 * holds its own. At the name's last read the copy is not needed, so what keeps the value takes
 * the name's own, and the name is unset. A read is the last when no line after it can read the
 * name before a line sets it again. Lines under a word may run again, and lines run in order: a
 * word that ends ends the word it is in. A name a word's C reads after its lines, as `for each`
 * reads its item, a word's places, and shared names are never moved. */
static int reads_of(const List *statements, int n);
static int reads_in(const Node *node, int n) {
    if (!node) return 0;
    if (node->what == VARIABLE) return node->variable == n;
    int count = 0;
    for (int i = 0; i < node->length; i++)
        if (i != node->naming - 1 || (node->word->sets_name && node->word->reads_name)) count += reads_in(node->at[i], n);
    return count + reads_of(&node->block, n);
}
static int reads_of(const List *statements, int n) {
    int count = 0;
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        count += reads_in(s->node, n) + reads_of(&s->block, n);
    }
    return count;
}
static int reads_line(const Statement *s, int n) { return reads_in(s->node, n) + reads_of(&s->block, n); }
/* a line that sets the name n, all of it run, and reads it not */
static bool sets_again(const Statement *s, int n) {
    const Node *node = s->node;
    if (!node || node->what != CALL || !node->naming || node->at[node->naming - 1]->variable != n || s->block.length) return false;
    const Word *word = node->word;
    if (later_places(word) || block_places(word) || word->reads_name) return false;
    if (word->sets_name && word->set_from < 0) return false;
    return reads_in(node, n) == 0;
}
static bool never_moved(const Scope *scope, const List *statements, int n);
static bool names_read_by_c(const Node *node, int n) {
    if (!node) return false;
    if (node->what == CALL && node->naming && node->word->sets_name && node->word->reads_name && node->at[node->naming - 1]->variable == n) return true;
    for (int i = 0; i < node->length; i++)
        if (names_read_by_c(node->at[i], n)) return true;
    return never_moved(NULL, &node->block, n);
}
static bool never_moved(const Scope *scope, const List *statements, int n) {
    if (scope && (n < scope->parameters || global_of(scope, n))) return true;
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        if (names_read_by_c(s->node, n) || never_moved(NULL, &s->block, n)) return true;
    }
    return false;
}
typedef struct { const List *lines; size_t at; const Statement *owner; /* whose lines, or NULL: the word's */ } Level;
static bool read_last(const Level *path, int depth, int n) {
    for (int j = depth; j >= 0; j--) {
        const List *lines = path[j].lines;
        for (size_t i = path[j].at + 1; i < lines->length; i++) {
            if (sets_again(lines->at[i], n)) return true;
            if (reads_line(lines->at[i], n)) return false;
        }
        if (!path[j].owner) return true; /* the word's own lines end */
        /* the lines run again: from their first, a line must set it before any reads it */
        bool set = false;
        for (size_t i = 0; i < path[j].at && !set; i++) {
            if (sets_again(lines->at[i], n)) set = true;
            else if (reads_line(lines->at[i], n)) return false;
        }
        if (j == depth && !set) return false; /* the read itself would run again */
        if (reads_line(path[j].owner, n) != reads_of(lines, n)) return false; /* the line they are under reads it */
    }
    return true;
}
/* the reads in a line that run once: not in its lines, nor in a later place */
static void once(Node *node, List *found) {
    if (!node) return;
    if (node->what == VARIABLE) { push(found, node); return; }
    unsigned later = node->what == CALL ? later_places(node->word) : 0;
    for (int i = 0; i < node->length; i++)
        if (!(later & 1u << i) && i != node->naming - 1 && node->at[i]->what != BLOCK) once(node->at[i], found);
}
static void each_lines(const Scope *scope, const List *body, List *lines, Level *path, int depth);
static void blocks_in(const Scope *scope, const List *body, Node *node, Level *path, int depth, const Statement *owner) {
    if (!node) return;
    for (int i = 0; i < node->length; i++) blocks_in(scope, body, node->at[i], path, depth, owner);
    if (node->block.length) path[depth + 1].owner = owner, each_lines(scope, body, &node->block, path, depth + 1);
}
static void each_lines(const Scope *scope, const List *body, List *lines, Level *path, int depth) {
    if (depth >= 63) return; /* deeper lines are not moved from */
    const Statement *owner = path[depth].owner;
    for (size_t i = 0; i < lines->length; i++) {
        Statement *s = lines->at[i];
        path[depth] = (Level){lines, i, owner};
        List found = {0};
        once(s->node, &found);
        for (size_t f = 0; f < found.length; f++) {
            Node *read = found.at[f];
            int n = read->variable;
            if (reads_line(s, n) == 1 && !never_moved(scope, body, n) && read_last(path, depth, n)) read->last = true;
        }
        blocks_in(scope, body, s->node, path, depth, s);
        if (s->block.length) path[depth + 1].owner = s, each_lines(scope, body, &s->block, path, depth + 1);
        path[depth] = (Level){lines, i, owner};
    }
}
static void find_last_reads(Body *body) {
    Level path[64] = {{0}};
    each_lines(&body->scope, &body->lines, &body->lines, path, 0);
}

/* a def-phrase word: straight to the function for the kinds, or a choice by the tags */
/* what is checked, as the program runs, to call the function for kinds `one` of a place: a list
 * of one kind by its items, any other one kind by its tag, and the rest of a list by not being of
 * a kind of item that has a function of its own */
static const char *test_for(const char *name, Kinds one, Kinds split) {
    Kinds items = ITEMS_OF(one);
    if (BASE(one) == LIST && split & items && !(items & ~split) && __builtin_popcount(items) == 1) return form("dl_items(%s) == %s", name, items_tag(items));
    Text test = {0};
    if (__builtin_popcount(BASE(one)) == 1) add(&test, "%s.tag == %s", name, tag_of(BASE(one)));
    if (one & LIST && split == ONE_KIND) add(&test, "%s!dl_items(%s)", test.length ? " && " : "", name);
    else if (one & LIST)
        for (Kinds k = split; k; k &= k - 1) add(&test, "%sdl_items(%s) != %s", test.length ? " && " : "", name, items_tag(k & -k));
    return test.length ? test.at : "1";
}
/* what a call under a TRY goes to: the function written to run there */
static const char *careful_one(Writer *w, Instance *to) {
    if (!w->careful) return "";
    to->careful = true;
    return "c";
}
static Value call(Writer *w, Word *word, Value *values, Kinds result, const char *where) {
    Kinds given[8];
    Choices each;
    for (int n = 0; n < word->takes; n++) given[n] = values[n].kinds;
    int all = choices(w->program, word, given, &each);
    Value out = fresh(w, result, empty(result));
    Kinds any[8];
    for (int n = 0; n < word->takes; n++) any[n] = all <= MOST ? 0 : ANY;
    if (all <= MOST) choice(&each, word->takes, 0, any);
    bool handed = through(w, instance_for(w->types, word, any));
    if (!handed && of_library(w, word) && !in_library(w, w->line->file)) add(&w->out, "dl_user = %s;\n", where);
    if (!handed) add(&w->out, "dl_enter(%s);\n", where);
    for (int c = 0; c < (all <= MOST ? all : 1); c++) {
        Kinds one[8];
        if (all <= MOST) choice(&each, word->takes, c, one);
        else for (int n = 0; n < word->takes; n++) one[n] = ANY;
        Instance *to = instance_for(w->types, word, one);
        Text test = {0}, passed = {0};
        for (int n = 0; n < word->takes; n++) {
            if (all <= MOST && each.count[n] > 1) add(&test, "%s%s", test.length ? " && " : "", test_for(box(values[n].name, values[n].kinds), one[n], each.split[n]));
            add(&passed, "%s%s", n || handed ? ", " : "", changed_places(word) & 1u << n ? values[n].name : as(values[n], one[n]));
        }
        if (all > 1 && all <= MOST) add(&w->out, "%sif (%s) ", c ? "else " : "", test.at);
        Value got = {form("f%d%s(%s%s)", to->number, careful_one(w, to), handed ? where : "", passed.length ? passed.at : ""), true, to->result, 0};
        add(&w->out, "{ %s got = %s; %s = %s; }\n", held(to->result), got.name, out.name, as((Value){"got", true, to->result, 0}, result));
    }
    if (all > 1 && all <= MOST) add(&w->out, "else dl_error(%s, \"the compiler mistook a kind\");\n", where);
    if (!handed) add(&w->out, "dl_leave();\n");
    if (!plain(result)) holds(w, out.name);
    return out;
}

static bool in_node(const Node *node, int n);
static void known(Writer *w, const Line *proof, const Line *use, bool proved) {
    Told *told = take(sizeof *told);
    *told = (Told){proof, use, proved};
    push(&w->program->told_of, told);
}
/* C that asks ASKED, a line of what WORD promises, of these values, and stops at WHERE when it does not hold */
static void ask(Writer *w, const Word *word, Word *asked, Value *values, const Kinds *given, const char *where) {
    const Line *proof = asked->line->below.at[0];
    const Node *line = ((Statement *)asked->body->lines.at[0])->node;
    if (called(w->types, asked, given) != BOOL) fail(proof, "a line under `%s` asks something of the places, as `REST is less than 100` does: this is not a question", title_of(w->program, PROOFS));
    Text names = {0}, said = {0};
    int count = 0, about = -1; /* the one it is about: what the def gave, or the one place it asks of */
    for (int n = 0; n < asked->takes; n++)
        if (in_node(line, n)) count++, about = n;
    const char *phrase = phrase_text(word, 0), *name = about >= 0 ? asked->names[about] : "";
    size_t length = strlen(name);
    bool first = (count == 1 || asked->about_result) && !strncmp(proof->text, name, length) && proof->text[length] == ' ';
    count = 0;
    for (int k = 0; k < asked->takes; k++) { /* it first; about the result, every place says how to have it again */
        int n = !first ? k : !k ? about : k - 1 < about ? k - 1 : k;
        if (!asked->about_result && !in_node(line, n)) continue;
        add(&names, "%s%s", count ? ", " : "", first && !k ? "0" : quoted(asked->names[n]));
        add(&said, "%s%s", count++ ? ", " : "", box(values[n].name, values[n].kinds));
        if (first && !asked->about_result) break;
    }
    Value holds_now = call(w, asked, values, BOOL, where);
    add(&w->out, "if (__builtin_expect(!%s, 0)) dl_broken(%s, %s, %d, (const char *const[]){%s}, (dl_value[]){%s});\n", holds_now.name, where,
        quoted(first ? form("%s of `%s`%s", name, phrase, proof->text + length) : form("in `%s`, %s", phrase, proof->text)),
        count, count ? names.at : "0", count ? said.at : "dl_nothing()");
}
/* What the def promises of its places is asked where it is used, so an error is at the line that uses it; what is
 * known to hold is not. AFTER: once the def has run, of the names it changes. */
static void promised(Writer *w, Node *node, Value *values, const char *where, bool after) {
    Word *word = node->word;
    unsigned changed = changed_places(word);
    for (size_t p = 0; p < word->promises.length; p++) {
        Word *asked = word->promises.at[p];
        if (asked->about_result) continue;
        const Node *line = ((Statement *)asked->body->lines.at[0])->node;
        Value now[8];
        Kinds given[8];
        bool again = false;
        for (int n = 0; n < word->takes; n++) {
            now[n] = values[n], given[n] = values[n].kinds;
            if (changed & 1u << n) now[n].name = form("v%d", node->at[n]->variable), again |= in_node(line, n);
        }
        if (after && !again) continue;
        bool proved = !after && surely_holds(w->types, w->instance, &w->held_true, asked, node->at);
        known(w, asked->line->below.at[0], w->line, proved);
        if (!proved) ask(w, word, asked, now, given, where);
    }
}
/* What it promises of the result is asked once, as it ends: the def is what is wrong then, so an error is at that line of
 * it. Each line that gives the word's value, NODE, may prove it. */
static void given_with(Writer *w, Node *node) {
    const Word *word = w->instance->word;
    for (size_t p = 0; word && p < word->promises.length; p++) {
        Word *asked = word->promises.at[p];
        if (asked->about_result && w->proved & 1ull << p && !result_holds(w->types, w->instance, &w->held_true, asked, node)) w->proved &= ~(1ull << p);
    }
}
static void ending_promises(Writer *w, Kinds result) {
    const Word *word = w->instance->word;
    if (!w->instance->result) return; /* it never ends */
    for (size_t p = 0; p < word->promises.length; p++) {
        Word *asked = word->promises.at[p];
        if (!asked->about_result) continue;
        const Line *proof = asked->line->below.at[0];
        bool proved = p < 64 && w->proved & 1ull << p && !(w->instance->result & NOTHING);
        known(w, proof, NULL, proved);
        if (proved) continue;
        Value now[8];
        const Kinds *kinds = ended_with(w->instance);
        Kinds given[8];
        for (int n = 0; n < asked->takes; n++) given[n] = kinds[n], now[n] = (Value){form("v%d", n), false, kinds[n], 0};
        now[asked->takes - 1] = (Value){"result", false, result, 0}, given[asked->takes - 1] = result;
        w->line = (Line *)proof, w->root = ((Statement *)asked->body->lines.at[0])->node;
        ask(w, word, asked, now, given, site(w));
    }
}
static Value call_def(Writer *w, Node *node, Value *values, Kinds result) {
    const char *where = site(w);
    promised(w, node, values, where, false);
    Value out = call(w, node->word, values, result, where);
    if (changed_places(node->word)) promised(w, node, values, where, true);
    return out;
}

/* Whole numbers that cannot reach 2^61 either way: a sum or difference of two of them fits in
 * 64 bits, so a word that `answers +` or `answers -` is C's own + or - for them, with no check,
 * and GCC can count a loop's turns ahead and run it several items at a time.
 * A name of a word's own is such a number when every line that sets it gives a number written
 * as text of at most 2^32 either way, itself, or itself plus or minus 1, as `count is count + 1`.
 * From 2^32 it takes 2^61 - 2^32 steps of one to reach 2^61: more than 70 years at a billion a
 * second, which no app runs. */
#define SMALL_START (INT64_C(1) << 32)
#define SMALL (INT64_C(1) << 61)
static bool literal_within(const Node *node, int64_t most) {
    if (node->what != INTEGER) return false;
    errno = 0;
    long long n = strtoll(node->text, NULL, 10);
    return !errno && n <= most && n >= -most;
}
static bool is_name(const Node *node, int n) { return node->what == VARIABLE && node->variable == n; }
static bool a_step(const Node *node, int n) { /* what a line may set the name n to */
    if (literal_within(node, SMALL_START) || is_name(node, n)) return true;
    if (node->what == CALL && node->word->does == CCODE && !node->naming) { /* `A if Q otherwise B`: what it gives is one of its places */
        unsigned gives = 0;
        for (size_t v = 0; v < node->word->versions.length; v++) gives |= ((const Version *)node->word->versions.at[v])->gives_places;
        if (gives) {
            for (int p = 0; p < node->length; p++)
                if (gives & 1u << p && !a_step(node->at[p], n)) return false;
            return true;
        }
    }
    if (node->what != CALL || !node->word->adds || node->naming) return false;
    const Node *one = node->at[1], *other = node->at[0];
    if (is_name(other, n) && one->what == INTEGER && !strcmp(one->text, "1")) return true;
    return node->word->adds == '+' && is_name(one, n) && other->what == INTEGER && !strcmp(other->text, "1");
}
static bool lines_only_step(const List *statements, int n);
static bool only_steps(const Node *node, int n) { /* whether the lines under it set n only by steps */
    if (!node) return true;
    if (node->what == CALL && node->naming && node->at[node->naming - 1]->variable == n && !(node->word->set_from >= 0 && a_step(node->at[node->word->set_from], n))) return false;
    for (int i = 0; i < node->length; i++)
        if (i != node->naming - 1 && !only_steps(node->at[i], n)) return false;
    return lines_only_step(&node->block, n);
}
static bool lines_only_step(const List *statements, int n) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        if (!only_steps(s->node, n) || !lines_only_step(&s->block, n)) return false;
    }
    return true;
}
static bool small(Writer *w, const Node *node) {
    if (literal_within(node, SMALL)) return true;
    if (node->what != VARIABLE) return false;
    int n = node->variable;
    const Scope *scope = &w->instance->body->scope;
    return n >= scope->parameters && !global_of(scope, n) && variable_kinds(w, n) == INT && lines_only_step(&w->instance->body->lines, n);
}

/* a value a C word takes over: the caller's own, which the caller then no longer drops */
static const char *kept(Writer *w, Value *value, Kinds to) {
    const char *mine = owned(w, *value, to);
    value->owned = false, value->moves = 0;
    return mine;
}
/* a C word: the version the kinds are sure to get, or the function that picks while running */
static Value native_call(Writer *w, Node *node, Value *values, Kinds result) {
    Word *word = node->word;
    Kinds given[8];
    for (int n = 0; n < word->takes; n++) given[n] = values[n].kinds;
    bool certain = false;
    int k = version_for(word, given, &certain);
    Text passed = {0};
    add(&passed, "%s", site(w));
    if (k < 0 || !certain) {
        for (int n = 0; n < word->takes; n++) add(&passed, ", %s", word->keeps & 1u << n ? kept(w, &values[n], ANY) : box(values[n].name, values[n].kinds));
        Value got = fresh(w, ANY, form("word%d(%s)", word->c_number, passed.at));
        if (!plain(result)) return (Value){got.name, true, result, 0};
        return fresh(w, result, as(got, result));
    }
    if (word->adds && values[0].kinds == INT && values[1].kinds == INT && small(w, node->at[0]) && small(w, node->at[1]))
        return fresh(w, INT, form("(%s %c %s)", as(values[0], INT), word->adds, as(values[1], INT)));
    Version *version = word->versions.at[k];
    for (int n = 0; n < word->takes; n++) {
        Kinds wanted = takes(version->given[n]);
        if (word->keeps & 1u << n) { /* the C takes it over */
            const char *mine = kept(w, &values[n], ANY);
            if (wanted == ANY || wanted & AS_READ) add(&passed, ", %s", mine);
            else add(&passed, ", %s.as.%s", same_tag(values[n].kinds, wanted) ? mine : form("dl_sure(%s, %s)", mine, tag_of(wanted)), field(wanted));
        } else if (wanted == ANY || wanted & AS_READ) add(&passed, ", %s", box(values[n].name, values[n].kinds));
        else if (plain(wanted)) add(&passed, ", %s", as(values[n], wanted));
        else add(&passed, ", %s.as.%s", same_tag(values[n].kinds, wanted) ? values[n].name : form("dl_sure(%s, %s)", values[n].name, tag_of(wanted)), field(wanted));
    }
    const char *made = form("word%d_%d(%s)", word->c_number, k, passed.at);
    if (!version->gives) {
        add(&w->out, "%s;\n", made);
        return (Value){"dl_nothing()", false, NOTHING, 0};
    }
    Kinds back = takes(version->gives); /* how C holds it */
    if (back == TEXT || BASE(back) == LIST || back == TABLE) made = form("dl_of_%s(%s)", back == TEXT ? "text" : back == TABLE ? "table" : "list", made);
    Value got = fresh(w, back & AS_READ ? ANY : back, made);
    got.kinds = back & AS_READ ? back : gives(version);
    return got;
}

/* A word with a block or a later place: its C is written here, with its places filled in. A
 * place that is worked out first is its value; a block is its lines; a later place is worked out
 * where the C uses it, as a truth, or in GIVE(PLACE), as what the word gives. `where` is the
 * place in the program. */
static const char *argument(Value value, const char *given) {
    if (!strcmp(given, "bool")) return truth(value); /* a question: any value is true or false */
    Kinds wanted = takes(given);
    if (wanted == ANY || wanted & AS_READ) return box(value.name, value.kinds);
    if (plain(wanted)) return as(value, wanted);
    return form("%s.as.%s", same_tag(value.kinds, wanted) ? value.name : form("dl_sure(%s, %s)", value.name, tag_of(wanted)), field(wanted));
}
typedef struct { Text out; const Line *line; const Node *root; bool calls; } Saved;
static Saved saving(Writer *w) {
    Saved saved = {w->out, w->line, w->root, w->calls};
    w->out = (Text){0};
    return saved;
}
static const char *restoring(Writer *w, Saved saved) {
    const char *made = w->out.at ? w->out.at : "";
    w->out = saved.out, w->line = (Line *)saved.line, w->root = saved.root, w->calls = saved.calls;
    return made;
}
/* a later place's value, as C that works it out where it stands: a truth, or a value of `kinds` */
static const char *later_value(Writer *w, Node *node, bool truth_of, Kinds kinds) {
    Saved saved = saving(w);
    Value value = emit(w, node, false);
    const char *name = form("l%d", w->next++);
    if (truth_of) {
        add(&w->out, "bool %s = %s;\n", name, truth(value));
        release(w, value);
    } else add(&w->out, "%s %s = %s;\n", held(kinds), name, owned(w, value, kinds));
    const char *made = restoring(w, saved);
    return form("({\n%s%s; })", made, name);
}
/* the C that ends the word being written with the value of NODE: what the word gives, the lists the
 * loops hold dropped, and then its end */
/* C that leaves the word: what its loops hold is let go of */
static void leaving(Writer *w) {
    for (size_t i = w->open.length; i-- > 0;) gone(w, w->open.at[i]), add(&w->out, "dl_drop(%s);\n", (const char *)w->open.at[i]);
    add(&w->out, "%sgoto end;\n", w->apart ? "*(bool *)names[0] = true;\n" : "");
    w->ends = true;
}
static const char *ending(Writer *w, Node *node) {
    Saved saved = saving(w);
    Value value = node ? emit(w, node, false) : (Value){"dl_nothing()", false, 0, 0}; /* END(): the word gives what it has */
    Kinds result = w->instance->result;
    if (node && value.kinds) given_with(w, node);
    if (!value.kinds) ;
    else if (value.kinds == NOTHING) release(w, value); /* it said nothing: the word gives what it has */
    else if (plain(result)) add(&w->out, "result = %s;\n", as(value, result));
    else {
        const char *mine = owned(w, value, ANY);
        add(&w->out, "dl_drop(result);\nresult = %s;\n", mine);
    }
    leaving(w);
    return restoring(w, saved);
}
/* where NAME is first written in CODE as a whole word, or NULL */
static bool name_char(char c);
static const char *written(const char *code, const char *name) {
    size_t length = strlen(name);
    for (const char *at = strstr(code, name); at; at = strstr(at + 1, name))
        if ((at == code || !name_char(at[-1])) && !name_char(at[length])) return at;
    return NULL;
}
/* the `)` that closes the `(` at OPEN, past C texts and letters, or NULL */
static const char *closing(const char *open) {
    int depth = 0;
    for (const char *at = open; *at; at++) {
        if (*at == '"' || *at == '\'') {
            char quote = *at;
            for (at++; *at && *at != quote; at++) if (*at == '\\' && at[1]) at++;
            if (!*at) return NULL;
            continue;
        }
        if (*at == '(') depth++;
        else if (*at == ')' && !--depth) return at;
    }
    return NULL;
}
static bool name_char(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
static void block(Writer *w, List *statements, Kinds result);
/* BODY, which runs under a TRY, with the frame for what it holds */
static const char *framed(Writer *w, const char *body) {
    if (!w->held) return body;
    return form("dl_value held[%zu];\nmemset(held, 0, sizeof held);\ndl_frame frame = {dl_frames, %zu, held};\ndl_frames = &frame;\n%sdl_frames = frame.outer;\n", w->held, w->held, body);
}
/* What QUESTION said holds in the lines after it, LINES from FROM on, or in the place NODE, when nothing there
 * sets a name it asks about */
static void holds_in(Writer *w, const Node *question, bool truth, const List *lines, size_t from, Node *node) {
    const Scope *scope = &w->instance->body->scope;
    List rest = {0};
    for (size_t i = from; lines && i < lines->length; i++) push(&rest, lines->at[i]);
    for (int n = 0; n < (int)scope->names.length; n++) {
        if (!in_node(question, n)) continue;
        const Global *global = global_of(scope, n);
        if ((global && global->set_by_words) || sets(&rest, n) || node_sets(node, n)) return;
    }
    Held *held = take(sizeof *held);
    *held = (Held){question, truth};
    push(&w->held_true, held);
}
/* the same for the place N of NODE, which runs only when what decides is yes, or no; gives how many held before */
static size_t chosen(Writer *w, Node *node, int n) {
    size_t before = w->held_true.length;
    int decides = decides_place(node->word), nth = 0;
    for (int p = 0; p < n; p++) nth += (later_places(node->word) >> p) & 1;
    if (decides >= 0 && nth < 2) holds_in(w, node->at[decides], nth == 0, NULL, 0, node->at[n]);
    return before;
}
static bool in_node(const Node *node, int n) {
    if (!node) return false;
    if (node->what == VARIABLE && node->variable == n) return true;
    for (int i = 0; i < node->length; i++) if (in_node(node->at[i], n)) return true;
    for (size_t i = 0; i < node->block.length; i++) {
        List rest = ((Statement *)node->block.at[i])->block;
        if (in_node(((Statement *)node->block.at[i])->node, n)) return true;
        Node under = {.what = BLOCK, .block = rest};
        if (rest.length && in_node(&under, n)) return true;
    }
    return false;
}
/* C that runs NODE in a function of its own, under a TRY: true when nothing went wrong. That function
 * gets where each name it reads or sets is, so what it changed stays changed. */
static const char *tried_apart(Writer *w, Node *node) {
    const Scope *scope = &w->instance->body->scope;
    int number = w->trials++;
    Text names = {0}, open = {0}, shut = {0};
    bool lines = node->what == BLOCK; /* a line before: what it gives, and its `finish`, are the body's */
    Kinds whole = w->instance->result ? w->instance->result : NOTHING;
    const char *ended = lines ? form("ended%d", number) : NULL;
    int passed = 0;
    if (lines) {
        add(&names, "&%s", ended), passed++;
        add(&open, "#define result (*(%s *)out)\n", held(whole)), add(&shut, "#undef result\n");
    }
    for (int n = 0; n < (int)scope->names.length; n++) {
        if (!in_node(node, n)) continue;
        if (global_of(scope, n)) { /* the shared one, there as here */
            int g = global_of(scope, n)->number;
            add(&open, "#define v%d g%d\n#define has%d has_g%d\n", n, g, n, g), add(&shut, "#undef v%d\n#undef has%d\n", n, n);
            continue;
        }
        Kinds kinds = variable_kinds(w, n);
        add(&open, "#define v%d (*(%s *)names[%d])\n", n, held(kinds), passed), add(&shut, "#undef v%d\n", n);
        add(&names, "%s(void *)&v%d", passed++ ? ", " : "", n);
        if (plain(kinds) && n >= scope->parameters) {
            add(&open, "#define has%d (*(bool *)names[%d])\n", n, passed), add(&shut, "#undef has%d\n", n);
            add(&names, ", (void *)&has%d", n), passed++;
        }
    }
    Saved saved = saving(w);
    bool careful = w->careful; List slots = w->slots; size_t held_now = w->held;
    w->careful = true, w->slots = (List){0}, w->held = 0;
    bool apart = w->apart, ends = w->ends, calls = w->calls;
    List around = w->open; Line *line = w->line; const Node *root = w->root;
    if (lines) {
        w->apart = true, w->ends = false, w->open = (List){0};
        block(w, &node->block, w->gives);
        if (w->ends) add(&w->out, "end:;\n");
    } else release(w, emit(w, node, false));
    const char *made = restoring(w, saved), *body = framed(w, made);
    bool leaves = lines && w->ends;
    w->apart = apart, w->ends = ends, w->calls = calls, w->open = around, w->line = line, w->root = root;
    w->careful = careful, w->slots = slots, w->held = held_now;
    add(&w->trying, "static void try%d(const dl_site *, void **, void *);\n", number);
    add(&w->tries, "%sstatic void try%d(const dl_site *where, void **names, void *out) {\n%s}\n%s", open.at ? open.at : "", number, body, shut.at ? shut.at : "");
    const char *run = form("dl_tried(try%d, %s, (void *[]){%s}, %s)", number, w->through ? "where" : "0", names.at ? names.at : "0", lines ? "&result" : "0");
    if (!lines) return run;
    Saved here = saving(w);
    if (leaves) leaving(w);
    const char *left = restoring(w, here);
    return leaves ? form("({ bool %s = false, went = %s; if (%s) {\n%s} went; })", ended, run, ended, left) : form("({ bool %s = false; %s; })", ended, run);
}
static Value in_place(Writer *w, Node *node, Value *values, Kinds result) {
    Word *word = node->word;
    unsigned later = later_places(word), blocks = block_places(word), skipped = unchosen_places(w->instance, node);
    Kinds given[8];
    for (int n = 0; n < word->takes; n++) given[n] = !(later & 1u << n) ? values[n].kinds : blocks & 1u << n || skipped & 1u << n ? NOTHING : kinds_of(w->instance, node->at[n]);
    int k = sure_version(word, given);
    if (k < 0) fail(w->line, "the compiler cannot tell which `given` line of `%s` fits here: add one for `value`", phrase_text(word, 0));
    Version *version = word->versions.at[k];
    const char *where = NULL; /* made when the C names it */
    Text code = {0}, done = {0};
    raw(&code, &version->line->below);
    bool given_so = !version->gives_places && version->gives && code.at && written(code.at, "GIVE");
    Value out = version->adds ? fresh(w, result, "dl_of_list(dl_list_new())") : version->gives_places || given_so ? fresh(w, result, empty(result)) : (Value){"dl_nothing()", false, NOTHING, 0};
    /* a value the C uses after a block is kept: the block may set the name it came from */
    const char *after = NULL;
    for (int n = 0; n < word->takes && code.at; n++)
        if (blocks & 1u << n) {
            const char *at = written(code.at, word->names[n]);
            if (at && (!after || at < after)) after = at;
        }
    for (int n = 0; after && n < word->takes; n++)
        if (!(later & 1u << n) && n != word->sets_name - 1 && !plain(values[n].kinds) && !values[n].owned && written(after, word->names[n])) {
            values[n] = (Value){owned(w, values[n], values[n].kinds), true, values[n].kinds, 0};
            holds(w, values[n].name);
        }
    for (const char *at = code.at ? code.at : ""; *at;) {
        if (*at == '"' || *at == '\'') { /* a C text or letter, as it is */
            const char *end = at + 1;
            while (*end && *end != *at) end += *end == '\\' && end[1] ? 2 : 1;
            if (*end) end++;
            add(&done, "%.*s", (int)(end - at), at);
            at = end;
            continue;
        }
        if (!name_char(*at) || (at > code.at && name_char(at[-1]))) { add(&done, "%c", *at++); continue; }
        const char *end = at;
        while (name_char(*end)) end++;
        const char *said = copy(at, end - at);
        at = end;
        if (!strcmp(said, "where")) { add(&done, "%s", where ? where : (where = site(w))); continue; }
        if (given_so && !strcmp(said, "GIVE")) { /* GIVE(x): the C works x out */
            add(&done, "%s = ", out.name);
            continue;
        }
        if (!strcmp(said, "GIVE")) { /* GIVE(PLACE): the place's value is what the word gives */
            const char *open = at, *close;
            while (*open == ' ') open++;
            if (*open != '(' || !(close = strchr(open, ')'))) fail(version->line, "write GIVE(PLACE)");
            const char *inner = copy(open + 1, close - open - 1);
            at = close + 1;
            int n = -1;
            for (int p = 0; p < word->takes; p++)
                if (!strcmp(inner, word->names[p]) && version->gives_places & 1u << p) n = p;
            if (n < 0) fail(version->line, "GIVE takes a place that `gives` names: GIVE(%s)", inner);
            if (skipped & 1u << n) add(&done, "(void)0");
            else {
                size_t before = chosen(w, node, n);
                const char *value = later_value(w, node->at[n], false, result), *now = plain(result) ? "" : holding(w, out.name);
                w->held_true.length = before;
                add(&done, *now ? "({ %s = %s; %s})" : "%s = %s", out.name, value, now);
            }
            continue;
        }
        if (!strcmp(said, "ADD") && version->adds) { /* ADD(PLACE): the place's value goes in the list the word gives */
            const char *close = strchr(at, ')');
            if (*at != '(' || !close || strcmp(copy(at + 1, close - at - 1), word->names[version->adds - 1])) fail(version->line, "write ADD(%s): one place's values go in the list", word->names[version->adds - 1]);
            at = close + 1;
            add(&done, "dl_list_add(%s.as.list, dl_kept(%s))", out.name, later_value(w, node->at[version->adds - 1], false, ANY));
            continue;
        }
        if (!strcmp(said, "TRY")) { /* TRY(PLACE): works the place out, and is true; or that went wrong, and it is false */
            const char *open = at, *close;
            while (*open == ' ') open++;
            if (*open != '(' || !(close = strchr(open, ')'))) fail(version->line, "write TRY(PLACE)");
            const char *inner = copy(open + 1, close - open - 1);
            at = close + 1;
            int n = -1;
            for (int p = 0; p < word->takes; p++)
                if (!strcmp(inner, word->names[p]) && later & ~blocks & 1u << p) n = p;
            if (n < 0) fail(version->line, "TRY takes a later place: TRY(%s)", inner);
            add(&done, "%s", tried_apart(w, node->at[n]));
            continue;
        }
        if (!strcmp(said, "SET") || !strcmp(said, "SETS")) { /* SET(NAME, x): the name gets x; SETS(NAME): whether a block sets it */
            const char *open = at, *close;
            while (*open == ' ') open++;
            if (*open != '(' || !(close = closing(open))) fail(version->line, "write %s(NAME%s)", said, said[3] ? "" : ", VALUE");
            const char *inner = copy(open + 1, close - open - 1), *comma = said[3] ? NULL : strchr(inner, ',');
            at = close + 1;
            const char *name = comma ? copy(inner, comma - inner) : inner;
            while (*name == ' ') name++;
            if (!word->sets_name || node->naming != word->sets_name || strcmp(name, word->names[word->sets_name - 1]))
                fail(version->line, "%s takes the place that has its name: %s(%s)", said, said, node->naming ? word->names[node->naming - 1] : "NAME");
            int variable = node->at[node->naming - 1]->variable;
            if (said[3]) {
                bool set_there = false;
                for (int p = 0; p < word->takes; p++)
                    if (blocks & 1u << p && !(skipped & 1u << p)) set_there |= sets(&node->at[p]->block, variable);
                add(&done, "%d", set_there);
                continue;
            }
            if (!comma) fail(version->line, "write SET(NAME, VALUE)");
            Saved saved = saving(w);
            int from = word->set_from;
            if (from >= 0 && !strcmp(comma + 1 + strspn(comma + 1, " "), word->names[from])) { /* a place's value, which the name takes over */
                Kinds to = variable_kinds(w, variable);
                const char *new = owned(w, values[from], to);
                set(w, variable, (Value){plain(to) ? new : form("dl_kept(%s)", new), true, to, 0});
                values[from].owned = false;
            } else {
                bool whole = !strcmp(version->given[word->sets_name - 1], "int");
                set(w, variable, (Value){copy(comma + 1, strlen(comma + 1)), !whole, whole ? INT : ANY, 0});
            }
            add(&done, "{\n%s}", restoring(w, saved));
            continue;
        }
        if (!strcmp(said, "END")) { /* END(PLACE): the place's value is what the word this is in gives, and that word ends */
            const char *open = at, *close;
            while (*open == ' ') open++;
            if (*open != '(' || !(close = strchr(open, ')'))) fail(version->line, "write END(PLACE)");
            const char *inner = copy(open + 1, close - open - 1);
            at = close + 1;
            int n = -1;
            for (int p = 0; p < word->takes; p++)
                if (!strcmp(inner, word->names[p]) && later & ~blocks & 1u << p) n = p;
            if ((n < 0 && *inner) || !word->ends) fail(version->line, "END takes a later place of a word that ends, or nothing: END(%s)", inner);
            if (n >= 0 && skipped & 1u << n) { add(&done, "(void)0"); continue; }
            size_t before = n < 0 ? w->held_true.length : chosen(w, node, n);
            add(&done, "{\n%s}", ending(w, n < 0 ? NULL : node->at[n]));
            w->held_true.length = before;
            continue;
        }
        int n = -1;
        for (int p = 0; p < word->takes; p++)
            if (!strcmp(said, word->names[p])) n = p;
        if (n < 0) { add(&done, "%s", said); continue; }
        if (n == word->sets_name - 1) { /* the name it sets, as it is now */
            int variable = node->at[n]->variable;
            add(&done, "%s", !strcmp(version->given[n], "int") ? as((Value){form("v%d", variable), false, variable_kinds(w, variable), 0}, INT) : box(form("v%d", variable), variable_kinds(w, variable)));
            continue;
        }
        if (skipped & 1u << n) add(&done, blocks & 1u << n ? "{}" : strcmp(version->given[n], "bool") ? "(void)0" : "false"); /* never reached */
        else if (blocks & 1u << n) {
            Saved saved = saving(w);
            size_t held = w->open.length; /* an END inside drops what the word holds */
            for (int p = 0; p < word->takes; p++)
                if (!(later & 1u << p) && values[p].owned && !plain(values[p].kinds)) push(&w->open, (void *)values[p].name);
            int named = word->sets_name ? node->at[word->sets_name - 1]->variable : -1;
            bool was = named >= 0 && w->sure[named];
            if (version->set_before & 1u << n && named >= 0) w->sure[named] = true;
            size_t before = chosen(w, node, n);
            block(w, &node->at[n]->block, 0);
            w->held_true.length = before;
            if (named >= 0) w->sure[named] = was;
            w->open.length = held;
            add(&done, "{\n%s}", restoring(w, saved));
        } else if (later & 1u << n && !strcmp(version->given[n], "nothing")) { /* a step */
            Saved saved = saving(w);
            size_t before = chosen(w, node, n);
            release(w, emit(w, node->at[n], false));
            w->held_true.length = before;
            add(&done, "{\n%s}", restoring(w, saved));
        } else if (later & 1u << n) {
            if (strcmp(version->given[n], "bool")) fail(version->line, "a later place outside GIVE and END is a question, `given bool`, or a step, `given nothing`: %s", said);
            add(&done, "%s", later_value(w, node->at[n], true, BOOL));
        } else add(&done, "%s", argument(values[n], version->given[n]));
    }
    add(&w->out, "%s\n", done.at ? done.at : "");
    return out;
}

static Value emit(Writer *w, Node *node, bool ranges) {
    Kinds kinds = kinds_of(w->instance, node);
    switch (node->what) {
    case INTEGER: {
        errno = 0;
        long long n = strtoll(node->text, NULL, 10);
        if (errno) fail(w->line, "%s does not fit in 64 bits", node->text);
        return (Value){n == (-9223372036854775807LL - 1) ? "INT64_MIN" : form("INT64_C(%lld)", n), false, INT, 0};
    }
    case REAL: return (Value){form("((double)%s)", node->text), false, FLOAT, 0};
    case STRING_VALUE: return text(w, node->text);
    case VARIABLE: {
        int n = node->variable;
        Kinds held_as = variable_kinds(w, n);
        if (n >= w->instance->body->scope.parameters && !w->sure[n]) {
            if (w->careful) add(&w->out, plain(held_as) ? "if (!has%d) dl_never_set(%s, %s);\n" : "if (v%d.tag == DL_UNSET) dl_never_set(%s, %s);\n", n, site(w), quoted(node->text));
            else if (plain(held_as)) add(&w->out, "if (!has%d) dl_error(%s, \"%%s is not set yet\", %s);\n", n, site(w), quoted(node->text));
            else add(&w->out, "dl_need(v%d, %s, %s);\n", n, site(w), quoted(node->text));
        }
        /* a word the line calls may set a shared name: the line holds on to what it read */
        const Global *global = global_of(&w->instance->body->scope, n);
        if (global && global->set_by_words && w->calls && !plain(held_as)) return fresh(w, held_as, form("dl_keep(v%d)", n));
        return (Value){form("v%d", n), false, held_as, node->last && !global && n >= w->instance->body->scope.parameters && !plain(held_as) ? n + 1 : 0};
    }
    case LIST_VALUE: {
        Value list = fresh(w, kinds, "dl_of_list(dl_list_new())");
        for (int i = 0; i < node->length; i++) {
            Value item = emit(w, node->at[i], false);
            add(&w->out, "dl_list_add(%s.as.list, dl_kept(%s));\n", list.name, owned(w, item, ANY));
        }
        return list;
    }
    case BLOCK:
        block(w, &node->block, 0);
        return (Value){"dl_nothing()", false, NOTHING, 0};
    case CALL: break;
    }
    Word *word = node->word;
    Value values[8];
    bool reached = true;
    unsigned later = later_places(word);
    int decides = decides_place(word);
    Answer answer = decides >= 0 ? answered(w->instance, node->at[decides]) : AT_RUN;
    if (answer == NOT_YET) return kinds & ~NOTHING ? fresh(w, kinds, empty(kinds)) : (Value){"dl_nothing()", false, NOTHING, 0}; /* nothing ever gets here */
    if (word->ends && w->instance == w->types->instances.at[0])
        fail(w->line, "`%s` ends the word it is in, and gives that word's value, so it goes in a word", phrase_text(word, 0));
    for (int i = 0; i < word->takes; i++) {
        if (later & 1u << i) { values[i] = (Value){NULL, false, ANY, 0}; continue; } /* where its C uses it */
        if (i == decides && (answer == YES || answer == NO)) { values[i] = (Value){answer == YES ? "true" : "false", false, BOOL, 0}; continue; } /* known while compiling */
        if (i == node->naming - 1 && word->sets_name) { values[i] = (Value){"0", false, INT, 0}; continue; } /* the name its C sets */
        if (changed_places(word) & 1u << i) { /* the caller's name itself: the def sets it */
            if (node->at[i]->what != VARIABLE) fail(w->line, "`%s` changes %s: give it a name, not a value", phrase_text(word, 0), word->names[i]);
            release(w, emit(w, node->at[i], false)); /* as a read: it is set before */
            values[i] = (Value){form("&v%d", node->at[i]->variable), false, variable_kinds(w, node->at[i]->variable), 0};
            continue;
        }
        values[i] = i == node->naming - 1 ? text(w, node->at[i]->text) : emit(w, node->at[i], takes_as_read(word, i));
        reached &= values[i].kinds != 0;
    }
    bool frees = false; /* the def may let go of what a name had, when the name holds more than numbers and truths: what else it is given is held */
    for (int i = 0; i < word->takes; i++)
        if (changed_places(word) & 1u << i && !plain(values[i].kinds)) frees = true;
    for (int i = 0; frees && i < word->takes; i++)
        if (!(changed_places(word) & 1u << i) && !(later & 1u << i) && values[i].name && !values[i].owned && !plain(values[i].kinds))
            values[i] = fresh(w, values[i].kinds, form("dl_keep(%s)", values[i].name));
    if (!reached) { /* no value ever gets here */
        add(&w->out, "dl_error(%s, \"the compiler mistook a kind\");\n", site(w));
        return (Value){"dl_nothing()", false, 0, 0};
    }
    /* what the call gives, which for a word that names is what the name gets */
    Kinds back = node->naming && !word->sets_name ? variable_kinds(w, node->at[node->naming - 1]->variable) : kinds;
    Value result = in_place_word(word) ? in_place(w, node, values, back) : word->does == TREE ? call_def(w, node, values, back) : native_call(w, node, values, node->naming ? ANY : back);
    for (int i = 0; i < word->takes; i++)
        if (!(later & 1u << i)) release(w, values[i]);
    if (!ranges && (result.kinds & AS_READ)) /* only `for each` sees a range or stream */
        gone(w, result.name), result = fresh(w, listed(result.kinds), form("dl_listed(%s)", result.name));
    if (node->naming && !word->sets_name) {
        set(w, node->at[node->naming - 1]->variable, result);
        return (Value){"dl_nothing()", false, NOTHING, 0};
    }
    return result;
}

/* A body's value is that of the last line that has one; `result` is how it is held. */
/* A name is surely set after a line whose word sets it: the kernel writes what the word gives into
 * it, or the word's C starts with SET(NAME, as `NAME is VALUE` does, so nothing in the C can skip
 * it. Lines below a word may not run, so what they set is not sure after them; nor is a name that
 * C sets later on. A shared name is never moved, so once set it stays set. */
static void surely_set(Writer *w, const Statement *s) {
    const Node *node = s->node;
    if (s->question || !node || node->what != CALL || !node->naming || (node->word->sets_name && !node->word->sets_first)) return;
    w->sure[node->at[node->naming - 1]->variable] = true;
}
static void block(Writer *w, List *statements, Kinds result) {
    size_t names = w->instance->body->scope.names.length;
    bool *before = take(names ? names : 1);
    memcpy(before, w->sure, names);
    size_t held = w->held_true.length;
    for (size_t i = 0; i < statements->length; i++) {
        Statement *s = statements->at[i];
        w->line = s->line, w->root = s->node;
        w->calls = calls_def(s->node);
        w->gives = line_before(s) ? result : 0;
        add(&w->out, "{\n");
        Value value = emit(w, s->node, false);
        if (s->question) {
            add(&w->out, "bool asked = %s;\n", truth(value));
            release(w, value);
            add(&w->out, "if (asked) {\n");
            size_t outer = w->held_true.length;
            holds_in(w, s->node, true, &s->block, 0, NULL);
            block(w, &s->block, result);
            w->held_true.length = outer;
            add(&w->out, "}\n");
        } else if (!result || value.kinds == NOTHING || !value.kinds) release(w, value);
        else {
            given_with(w, s->node);
            if (!plain(result)) add(&w->out, "dl_answer(&result, %s);\n", owned(w, value, ANY));
            else if (!(value.kinds & NOTHING)) add(&w->out, "result = %s;\n", as(value, result));
            else {
                add(&w->out, "if (%s.tag != DL_NOTHING) result = %s;\n", value.name, as(value, result));
                release(w, value);
            }
        }
        add(&w->out, "}\n");
        surely_set(w, s);
        if (!s->question && surely_ends(w->instance, s->node)) break; /* the lines below it never run */
        /* `RULE when QUESTION.`, or lines under a question that end the word: below them the answer was no */
        const Statement *last = s->question && s->block.length ? s->block.at[s->block.length - 1] : NULL;
        int decides = s->node && s->node->what == CALL && s->node->word->ends ? decides_place(s->node->word) : -1;
        if (last && !last->question && surely_ends(w->instance, last->node)) holds_in(w, s->node, false, statements, i + 1, NULL);
        else if (!s->question && decides >= 0) holds_in(w, s->node->at[decides], false, statements, i + 1, NULL);
    }
    w->held_true.length = held;
    memcpy(w->sure, before, names);
}

static void declare(Writer *w) {
    Scope *scope = &w->instance->body->scope;
    for (size_t n = scope->parameters; n < scope->names.length; n++) {
        Kinds kinds = variable_kinds(w, n);
        Global *global = global_of(scope, n);
        if (global) { /* the body's variable is the shared one */
            add(&w->out, "#define v%zu g%d\n#define has%zu has_g%d\n", n, global->number, n, global->number);
            continue;
        }
        if (plain(kinds)) add(&w->out, "%s v%zu = 0; bool has%zu = false;\n", held(kinds), n, n);
        else if (w->careful) add(&w->out, "#define v%zu held[%zu]\n", n, w->held++);
        else add(&w->out, "dl_value v%zu = dl_unset();\n", n);
    }
}
static void drop_all(Writer *w) {
    Scope *scope = &w->instance->body->scope;
    for (size_t n = scope->parameters; n < scope->names.length; n++)
        if (!global_of(scope, n) && !plain(variable_kinds(w, n))) add(&w->out, "dl_drop(v%zu);\n", n);
}
static void undeclare(Writer *w) {
    Scope *scope = &w->instance->body->scope;
    for (size_t n = scope->parameters; n < scope->names.length; n++)
        if (global_of(scope, n)) add(&w->out, "#undef v%zu\n#undef has%zu\n", n, n);
        else if (w->careful && !plain(variable_kinds(w, n))) add(&w->out, "#undef v%zu\n", n);
}
static const char *signature(Writer *w, Instance *instance) {
    Text out = {0};
    bool handed = through(w, instance);
    /* a word that calls no def-phrase word is small and cannot recurse: the caller takes it in */
    add(&out, "static %s%s f%d%s(%s", thin(w->program, instance->word) ? "inline " : "", held(instance->result), instance->number, w->careful ? "c" : "", handed ? "const dl_site *where" : "");
    for (int n = 0; n < instance->word->takes; n++)
        if (changed_places(instance->word) & 1u << n) add(&out, "%s%s *p%d", n || handed ? ", " : "", held(instance->variables[n]), n);
        else add(&out, "%s%s v%d", n || handed ? ", " : "", held(instance->given[n]), n);
    add(&out, "%s)", instance->word->takes || handed ? "" : "void");
    return out.at;
}
/* A shared name with a `fixed` line is set by that line alone, to a value nothing can change in place. */
static void only_fixed(const Scope *scope, const List *statements);
static void only_fixed_in(const Scope *scope, const Node *node) {
    if (!node) return;
    only_fixed(scope, &node->block);
    for (int i = 0; i < node->length; i++) only_fixed_in(scope, node->at[i]);
}
static void only_fixed(const Scope *scope, const List *statements) {
    for (size_t i = 0; i < statements->length; i++) {
        const Statement *s = statements->at[i];
        only_fixed_in(scope, s->node); /* the lines under it first: the error is at the line itself */
        only_fixed(scope, &s->block);
        for (size_t n = 0; n < scope->names.length; n++) {
            const Global *global = global_of(scope, n);
            if (!global || !global->fixed) continue;
            const char *name = scope->names.at[n], *slash = strrchr(global->home->path, '/');
            bool here = s->line->number == global->fixed->number && s->line->source == global->fixed->source;
            if (!here && node_sets(s->node, n))
                fail(s->line, "`%s` is set once and for all, at line %d of %s: give this value another name", name, global->fixed->number, slash ? slash + 1 : global->home->path);
        }
    }
}
static void define(Writer *w, Instance *instance) {
    unsigned changed = changed_places(instance->word);
    for (size_t i = 0; i < instance->body->lines.length; i++)
        for (int n = 0; n < instance->word->takes; n++) {
            Statement *s = instance->body->lines.at[i];
            if (!(changed & 1u << n) && (node_sets(s->node, n) || sets(&s->block, n)))
                fail(s->line, "a word cannot set what it was given: %s. To set the name it is given, write `%s is changed` under `%s`", instance->word->names[n], instance->word->names[n], title_of(w->program, PHRASE));
        }
    for (int n = 0; n < instance->word->takes; n++)
        if (changed & 1u << n && !sets(&instance->body->lines, n)) fail(instance->word->line, "%s is changed, but no line sets it", instance->word->names[n]);
    w->instance = instance, w->next = 0, w->through = through(w, instance), w->ends = false, w->held_true.length = 0, w->proved = ~0ull;
    w->sure = take(instance->body->scope.names.length + 1);
    Kinds result = instance->result ? instance->result : NOTHING;
    Text before = w->out;
    if (w->careful) {
        w->out = (Text){0}, w->slots = (List){0}, w->held = 0;
        if (!plain(result)) w->held = 1, add(&w->out, "#define result held[0]\nresult = dl_nothing();\n");
        else add(&w->out, "%s result = 0;\n", held(result));
    } else add(&w->out, "%s {\n%s result = %s;\n", signature(w, instance), held(result), empty(result));
    for (int n = 0; n < instance->word->takes; n++) /* the caller's name, read and set where it is */
        if (changed & 1u << n) add(&w->out, "#define v%d (*p%d)\nbool has%d = true; (void)has%d;\n", n, n, n, n);
    declare(w);
    block(w, &instance->body->lines, result);
    if (w->ends) add(&w->out, "end:;\n");
    ending_promises(w, result);
    drop_all(w);
    if (w->careful) {
        const char *body = w->out.at;
        w->out = before;
        add(&w->out, "%s {\n%s", signature(w, instance), framed(w, body));
    }
    add(&w->out, "return result;\n}\n");
    if (w->careful && !plain(result)) add(&w->out, "#undef result\n");
    for (int n = 0; n < instance->word->takes; n++)
        if (changed & 1u << n) add(&w->out, "#undef v%d\n", n);
    undeclare(w);
    w->through = false;
}

/* NAME as a name C takes: letters, digits and `_` stay, a digit first has `_` before it, and any other
 * character is `_U` and its number: `X₂` is `X_U2082`, `1Δβ` is `_1_U0394_U03B2` */
const char *c_name(const char *name) {
    Text out = {0};
    add(&out, "%s", *name >= '0' && *name <= '9' ? "_" : "");
    for (const unsigned char *c = (const unsigned char *)name; *c;) {
        if (*c == '_' || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9')) { add(&out, "%c", *c++); continue; }
        unsigned code = *c, more = 0;
        if (*c >= 0xF0) code = *c & 0x07, more = 3;
        else if (*c >= 0xE0) code = *c & 0x0F, more = 2;
        else if (*c >= 0xC0) code = *c & 0x1F, more = 1;
        for (c++; more && (*c & 0xC0) == 0x80; more--) code = code << 6 | (*c++ & 0x3F);
        add(&out, "_U%04X", code);
    }
    return out.at;
}
/* the lines of a C word, its places by their C names: a place that is no C name (`X₂`) is rewritten
 * where the C says it, outside texts and characters */
static void raw_named(Text *out, List *lines, const Word *word) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        add(out, "%*s", line->indent, "");
        for (const char *s = line->text; *s;) {
            if (*s == '"' || *s == '\'') { /* a text or a character, as it is */
                const char *end = s + 1;
                while (*end && *end != *s) end += end[0] == '\\' && end[1] ? 2 : 1;
                if (*end) end++;
                add(out, "%.*s", (int)(end - s), s), s = end;
                continue;
            }
            const char *end = s;
            while (*end == '_' || isalnum((unsigned char)*end) || (unsigned char)*end >= 0x80) end++;
            if (end == s) { add(out, "%c", *s++); continue; }
            const char *said = copy(s, end - s);
            for (int n = 0; n < word->takes; n++)
                if (word->names[n] && !strcmp(word->names[n], said)) said = c_name(said);
            add(out, "%s", said), s = end;
        }
        add(out, "\n");
        raw_named(out, &line->below, word);
    }
}
static void raw(Text *out, List *lines) { /* C as it was written */
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        add(out, "%*s%s\n", line->indent, "", line->text);
        raw(out, &line->below);
    }
}

static const char *tag(const char *kind) {
    static const char *tags[][2] = {{"int", "DL_INT"}, {"float", "DL_FLOAT"}, {"text", "DL_TEXT"}, {"list", "DL_LIST"}, {"table", "DL_TABLE"}, {"bool", "DL_BOOL"}};
    for (size_t i = 0; i < sizeof tags / sizeof *tags; i++)
        if (!strcmp(kind, tags[i][0])) return tags[i][1];
    return NULL;
}
static const char *type(const char *kind) {
    if (!strncmp(kind, "list of ", 8)) return "dl_list";
    static const char *types[][2] = {{"int", "int64_t"}, {"bool", "bool"}, {"float", "double"}, {"text", "dl_text"},
                                     {"list", "dl_list"}, {"table", "dl_table"}, {"range", "dl_value"}, {"stream", "dl_value"}, {"value", "dl_value"}};
    for (size_t i = 0; i < sizeof types / sizeof *types; i++)
        if (!strcmp(kind, types[i][0])) return types[i][1];
    return "void";
}
static const char *unboxed(const char *kind, int n) {
    const char *name = form("a%d", n);
    if (!strcmp(kind, "int") || !strcmp(kind, "bool")) return form("%s.as.i", name);
    if (!strcmp(kind, "float")) return form("%s.as.f", name);
    if (!strcmp(kind, "text")) return form("%s.as.text", name);
    if (!strncmp(kind, "list", 4)) return form("%s.as.list", name); /* a list, or a list of one kind */
    if (!strcmp(kind, "table")) return form("%s.as.table", name);
    return name;
}
static const char *boxed(const char *kind, const char *call) {
    if (!strcmp(kind, "value") || !strcmp(kind, "range") || !strcmp(kind, "stream")) return call;
    return form("dl_%s(%s)", !strcmp(kind, "text") ? "of_text" : !strcmp(kind, "list") ? "of_list" : !strcmp(kind, "table") ? "of_table" : kind, call);
}

/* A word with a C body: a function for each version, and one that picks by the values. One that
 * gives a range or stream is written out where it is used, so the loop that goes through what it
 * makes sees how that is made. */
static const char *written_out(const Version *v) { return v->gives && takes(v->gives) & AS_READ ? " __attribute__((always_inline))" : ""; }
/* The versions of a word with a C name are helpers that other C calls: the C compiler alone picks
 * where they are written out, as for any C function, since each one written into a loop that calls
 * it would make the loop too big to run fast. The function that picks stays written in. */
static const char *inlined(const Word *word) { return word->c_name ? "static" : "static inline"; }
static void native(Writer *w, Word *word) {
    const char *picker = "";
    for (size_t k = 0; k < word->versions.length; k++) {
        Version *v = word->versions.at[k];
        if (*written_out(v)) picker = written_out(v);
        add(&w->out, "%s%s %s word%d_%zu(const dl_site *where", inlined(word), written_out(v), v->gives ? type(v->gives) : "void", word->c_number, k);
        for (int n = 0; n < word->takes; n++) add(&w->out, ", %s %s", type(v->given[n]), c_name(word->names[n]));
        add(&w->out, ") {\n(void)where;\n#line %d %s\n", v->line->number + 1, quoted(v->line->file));
        raw_named(&w->out, &v->line->below, word);
        add(&w->out, "}\n");
    }
    add(&w->out, "static inline%s dl_value word%d(const dl_site *where", picker, word->c_number);
    for (int n = 0; n < word->takes; n++) add(&w->out, ", dl_value a%d", n);
    add(&w->out, ") {\n(void)where;\n");
    bool open = true;
    for (size_t k = 0; k < word->versions.length && open; k++) {
        Version *v = word->versions.at[k];
        Text test = {0}, passed = {0};
        add(&passed, "where");
        for (int n = 0; n < word->takes; n++) {
            if (!strncmp(v->given[n], "list of ", 8)) add(&test, "%sdl_items(a%d) == %s", test.length ? " && " : "", n, items_tag(ITEMS_OF(takes(v->given[n]))));
            else if (tag(v->given[n])) add(&test, "%sa%d.tag == %s", test.length ? " && " : "", n, tag(v->given[n]));
            add(&passed, ", %s", unboxed(v->given[n], n));
        }
        open = test.length != 0;
        if (open) add(&w->out, "if (%s) ", test.at);
        const char *call = form("word%d_%zu(%s)", word->c_number, k, passed.at);
        if (v->gives) add(&w->out, "return %s;\n", boxed(v->gives, call));
        else add(&w->out, "{ %s; return dl_nothing(); }\n", call);
    }
    if (open) {
        Tokens *pattern = word->patterns.at[0];
        Text said = {0}, values = {0};
        for (int i = 0, n; i < pattern->length; i++) add(&said, "%s%s", i ? " " : "", is_slot(pattern->at[i].text, &n) ? word->names[n] : pattern->at[i].text);
        for (int n = 0; n < word->takes; n++) add(&values, "%sa%d", n ? ", " : "", n);
        add(&w->out, "dl_unfit(where, %s, %d, (dl_value[]){%s});\n", quoted(said.at), word->takes, word->takes ? values.at : "dl_nothing()");
    }
    add(&w->out, "}\n");
}

/* A C word with a C name: C anywhere calls it by that name, with its places and then `where`.
 * With one version it is that version, taking and giving its kinds; with more, the one that
 * picks, taking and giving values. */
static void c_named(Text *out, const Word *word) {
    if (!word->c_name) return;
    if (word->does != CCODE || in_place_word(word)) fail(word->line, "a word with a C name is a C function: no indented, later or naming places, and no END");
    const Version *v = word->versions.length == 1 ? word->versions.at[0] : NULL;
    if (v) add(out, "static %s word%d_0(const dl_site *where", v->gives ? type(v->gives) : "void", word->c_number);
    else add(out, "static inline dl_value word%d(const dl_site *where", word->c_number);
    for (int n = 0; n < word->takes; n++) add(out, ", %s", v ? type(v->given[n]) : "dl_value");
    add(out, ");\n#define %s(", word->c_name);
    for (int n = 0; n < word->takes; n++) add(out, "a%d, ", n);
    add(out, "where) word%d%s(where", word->c_number, v ? "_0" : "");
    for (int n = 0; n < word->takes; n++) add(out, ", a%d", n);
    add(out, ")\n");
}

char *translate(Program *program) {
    program->told_of = (List){0};
    int c_words = 0;
    for (size_t i = 0; i < program->words.length; i++) {
        Word *word = program->words.at[i];
        if (word->does == CCODE) word->c_number = c_words++;
    }
    Writer w = {.program = program, .types = work_out(program)};
    Text head = {0};
    add(&head, "#include \"dl.h\"\n");
    for (size_t i = 0; i < program->words.length; i++) c_named(&head, program->words.at[i]);
    for (size_t i = 0; i < program->shared.length; i++) raw(&head, &((Line *)program->shared.at[i])->below);
    for (size_t i = 0; i < program->words.length; i++)
        if (((Word *)program->words.at[i])->does == CCODE && !in_place_word(program->words.at[i])) native(&w, program->words.at[i]);
    Text natives = w.out;
    w.out = (Text){0};
    size_t found = w.types->instances.length;
    for (size_t i = 1; i < found; i++) {
        Instance *instance = w.types->instances.at[i];
        set_by(&instance->body->scope, &instance->body->lines);
    }
    for (size_t i = 0; i < found; i++) {
        const Instance *instance = w.types->instances.at[i];
        only_fixed(&instance->body->scope, &instance->body->lines);
    }
    for (size_t i = 0; i < program->globals.length; i++) {
        const Global *global = program->globals.at[i];
        if (global->fixed && global->kinds & (LIST | TABLE))
            fail(global->fixed, "`%s` is set once and for all, so it is a number, a text or a truth, and this can be a list or a table: what is in one can change", global->name);
    }
    for (size_t i = 0; i < found; i++) find_last_reads(((Instance *)w.types->instances.at[i])->body);
    for (size_t i = 0; i < program->globals.length; i++) {
        Global *global = program->globals.at[i];
        if (plain(global->kinds)) add(&w.out, "static %s g%d; static bool has_g%d;\n", held(global->kinds), global->number, global->number);
        else add(&w.out, "static dl_value g%d;\n", global->number);
    }
    for (size_t i = 1; i < found; i++) add(&w.out, "%s;\n", signature(&w, w.types->instances.at[i]));
    Text said_first = w.out;
    w.out = (Text){0};
    for (size_t i = 1; i < found; i++) define(&w, w.types->instances.at[i]);
    if (w.types->instances.length != found) fail(NULL, "the compiler found a call it had not worked out");
    w.instance = w.types->instances.at[0], w.next = 0, w.held_true.length = 0;
    w.sure = take(w.instance->body->scope.names.length + 1);
    add(&w.out, "static void program(void) {\n");
    for (size_t i = 0; i < program->globals.length; i++) {
        Global *global = program->globals.at[i];
        if (!plain(global->kinds)) add(&w.out, "g%d = dl_unset();\n", global->number);
    }
    declare(&w);
    List *body = &w.instance->body->lines;
    for (size_t i = 0; i < body->length; i++) {
        add(&w.out, "{\ndl_value result = dl_nothing();\n");
        List one = {0};
        push(&one, body->at[i]);
        block(&w, &one, ANY);
        surely_set(&w, body->at[i]); /* the program's lines run one after another, as a block's do */
        add(&w.out, "dl_result(result);\ndl_drop(result);\n}\n");
    }
    drop_all(&w);
    for (size_t i = 0; i < program->globals.length; i++) {
        Global *global = program->globals.at[i];
        if (!plain(global->kinds)) add(&w.out, "dl_drop(g%d);\n", global->number);
    }
    undeclare(&w);
    add(&w.out, "}\n");
    /* the functions that run under a TRY, and those they call, and so on */
    w.careful = true;
    for (bool more = true; more;) {
        more = false;
        for (size_t i = 1; i < found; i++) {
            Instance *instance = w.types->instances.at[i];
            if (!instance->careful || instance->written) continue;
            instance->written = more = true;
            add(&w.trying, "%s;\n", signature(&w, instance));
            define(&w, instance);
        }
    }
    add(&said_first, "%s%s%s", w.trying.at ? w.trying.at : "", w.out.at, w.tries.at ? w.tries.at : "");
    w.out = said_first;
    Text all = {0};
    add(&all, "%s%s#line 1 \"words\"\n%s#line 1 \"program\"\n%sint main(void) {\n%sreturn dl_run(program);\n}\n", head.at, w.fixed.at ? w.fixed.at : "", natives.at ? natives.at : "", w.out.at, w.setup.at ? w.setup.at : "");
    return all.at;
}
