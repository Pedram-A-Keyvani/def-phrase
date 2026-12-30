/* What follows from what is known. Each line under a `Proofs:` is a choice of answers, one of which is so: `C when Q` is
 * C, or not Q. When all but one of them are known not to be so, the last is. It is asked of the values a goal and the
 * facts speak of, and of no other, so it ends. To show a goal, take it not to be so, and see something be both so and
 * not. A phrase stays closed here: only its own lines say what it means, and only when they are proven (proofs.c). */
#include "inside.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ---- the signs of C, of two numbers and of what two numbers can be: a word is one of them by its `as_c` */
#define EXACT 9007199254740992.0 /* whole numbers up to it are all told apart */
static bool is_whole(double n) { return n >= -EXACT && n <= EXACT && n == (double)(int64_t)n; }
bool worked_out(const char *sign, double a, double b, double *out) {
    bool or_same = sign[1] == '=';
    switch (*sign) {
    case '+': return *out = a + b, true;
    case '-': return *out = a - b, true;
    case '*': return *out = a * b, true;
    case '/': return b != 0 && (*out = a / b, true);
    case '%': return b != 0 && is_whole(a) && is_whole(b) && (*out = (double)((int64_t)a % (int64_t)b), true);
    case '<': return *out = or_same ? a <= b : a < b, true;
    case '>': return *out = or_same ? a >= b : a > b, true;
    }
    return false;
}
/* the one line a word is, when that line is its value */
const Node *one_line(const Word *word) {
    if (word->does != TREE || !body_of((Word *)word) || word->body->lines.length != 1 || changed_places(word)) return NULL;
    const Statement *s = word->body->lines.at[0];
    return s->question || s->block.length || !s->node || (s->node->what == CALL && s->node->naming) ? NULL : s->node;
}
static bool compares(const Word *word) { return word->as_c && strchr("<>", *word->as_c); }

enum { MOST_STEPS = 2000, MOST_FOLLOWED = 250000 };
static int steps_left;
/* whether a word gives the same answer each time it is asked of the same: nothing outside, no shared name */
static bool same_each_time(const Word *word, int depth);
static bool node_same_each_time(const Node *node, int depth);
static bool lines_same_each_time(const List *lines, int depth) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        if (!node_same_each_time(s->node, depth) || !lines_same_each_time(&s->block, depth)) return false;
    }
    return true;
}
static bool node_same_each_time(const Node *node, int depth) {
    if (!node) return true;
    if (--steps_left < 0 || (node->what == CALL && !same_each_time(node->word, depth))) return false;
    for (int i = 0; i < node->length; i++)
        if (!node_same_each_time(node->at[i], depth)) return false;
    return lines_same_each_time(&node->block, depth);
}
static bool same_each_time(const Word *word, int depth) {
    if (word->does == CCODE) return !word->outside;
    if (depth > 6 || !body_of((Word *)word) || word->outside) return false;
    for (size_t n = 0; n < word->body->scope.names.length; n++)
        if (global_of(&word->body->scope, n)) return false;
    static const Word *inside[8]; /* a word that calls itself does as its other lines do */
    for (int i = 0; i <= depth && i < 8; i++) if (inside[i] == word) return true;
    inside[depth] = word;
    bool same = lines_same_each_time(&word->body->lines, depth + 1);
    inside[depth] = NULL;
    return same;
}
bool gives_the_same(const Node *node) { return steps_left = MOST_STEPS, node_same_each_time(node, 0); }
/* Whether nothing in NODE can change a list or a table that was there before it. A word in C says what it changes (`LIST is
 * changed`), and a phrase is looked into, IN its body: a list that a name of its own was set to is its own. */
static bool loops_with(const List *lines, int name);
static bool loops_with_in(const Node *node, int name) { /* a line sets NAME to what is in a list, and not to a copy: `for each NAME in LIST` */
    if (!node) return false;
    if (node->naming && node->at[node->naming - 1]->variable == name && !(node->word->sets_name && node->word->set_from >= 0)) return true;
    for (int i = 0; i < node->length; i++) if (loops_with_in(node->at[i], name)) return true;
    return loops_with(&node->block, name);
}
static bool loops_with(const List *lines, int name) {
    for (size_t i = 0; i < lines->length; i++)
        if (loops_with_in(((const Statement *)lines->at[i])->node, name) || loops_with(&((const Statement *)lines->at[i])->block, name)) return true;
    return false;
}
enum { SOMETHING = 1 << 8 }; /* what no place of the phrase is */
static List looked_into; /* of Word: those of the search that goes on */
static bool learned;     /* one of them changes more than was known */
static unsigned changes_of_lines(const List *lines, const Body *in);
static unsigned changes_of(Word *word) { /* a bit for each place whose list the word changes */
    if (word->does == CCODE) return places_named(word, &word->changed);
    if (!body_of((Word *)word)) return SOMETHING;
    if (word->changes_known) return word->changes;
    for (size_t i = 0; i < looked_into.length; i++) if (looked_into.at[i] == word) return word->changes; /* so far */
    push(&looked_into, word);
    unsigned all = word->changes | changes_of_lines(&word->body->lines, word->body);
    learned |= all != word->changes;
    return word->changes = all;
}
static unsigned owners(const Node *node, const Body *in) { /* whose the list NODE is part of, IN the body of a word */
    unsigned all = 0;
    if (node->what == VARIABLE) {
        if (!in || global_of(&in->scope, node->variable) || loops_with(&in->lines, node->variable)) return SOMETHING;
        return node->variable < in->scope.parameters ? 1u << node->variable : 0;
    }
    for (int i = 0; i < node->length; i++) all |= owners(node->at[i], in);
    return all;
}
static unsigned changes_in(const Node *node, const Body *in) {
    if (!node) return 0;
    unsigned all = changes_of_lines(&node->block, in);
    for (int i = 0; i < node->length; i++) all |= changes_in(node->at[i], in);
    if (node->what != CALL) return all;
    unsigned changed = changes_of(node->word);
    bool set = !node->naming; /* `for each n in LIST` changes LIST where its lines set n */
    for (int p = 0; !set && p < node->length; p++) set = sets(&node->at[p]->block, node->at[node->naming - 1]->variable);
    if (node->word->does == CCODE && !set) return all;
    for (int p = 0; p < node->length; p++) if (changed & 1u << p) all |= owners(node->at[p], in);
    return all | (changed & SOMETHING);
}
static unsigned changes_of_lines(const List *lines, const Body *in) {
    unsigned all = 0;
    for (size_t i = 0; i < lines->length; i++) all |= changes_in(((const Statement *)lines->at[i])->node, in) | changes_of_lines(&((const Statement *)lines->at[i])->block, in);
    return all;
}
bool changes_nothing(const Node *node) {
    unsigned all;
    do looked_into = (List){0}, learned = false, all = changes_in(node, NULL); while (learned); /* words may call each other */
    for (size_t i = 0; i < looked_into.length; i++) ((Word *)looked_into.at[i])->changes_known = true;
    return !all;
}
/* whether WORD changes nothing, and gives the same each time: worked out once for each */
bool steady(const Word *word) {
    static struct { const Word *word; const Body *body; bool is; } known[4096];
    size_t at = ((uintptr_t)word >> 4) % 4096;
    if (known[at].word != word || known[at].body != word->body) steps_left = MOST_STEPS, known[at].is = !word->changed.length && same_each_time(word, 0) && changes_nothing(call_of((Word *)word)), known[at].word = word, known[at].body = word->body;
    return known[at].is;
}

/* ---- lines, and what is put in their places */
const Node *filled_in(const Node *node, const Node *const *places, int takes) {
    if (node->what == VARIABLE) return node->variable < takes && places[node->variable] ? places[node->variable] : node;
    if (!node->length || node->what == BLOCK) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)filled_in(node->at[i], places, takes);
    return made;
}
bool calls(const Node *node, const Word *word) {
    if (node->what == CALL && node->word == word) return true;
    for (int i = 0; i < node->length; i++) if (calls(node->at[i], word)) return true;
    return false;
}
/* a call of WORD with its own places in them */
const Node *call_of(Word *word) {
    Node *call = take(sizeof *call);
    *call = (Node){.what = CALL, .word = word, .length = word->takes, .at = take((word->takes + 1) * sizeof(Node *))};
    for (int n = 0; n < word->takes; n++) call->at[n] = take(sizeof(Node)), *call->at[n] = (Node){.what = VARIABLE, .variable = n, .text = word->names[n]};
    return call;
}
Known plain_known(const Node *node, bool truth) { /* `not Q` is Q, and it is not so */
    while (node->what == CALL && node->word->answers == ASKS_NOT) node = node->at[0], truth = !truth;
    return (Known){node, truth, NULL};
}
void know(List *facts, Known fact) {
    Known *kept = take(sizeof *kept);
    *kept = fact, push(facts, kept);
}
/* the place of a rule (`RULE when QUESTION`) that it does or gives, or -1 */
int rule_place(const Word *word) {
    unsigned later = later_places(word);
    if (word->does != CCODE || decides_place(word) < 0 || block_places(word) || !later || later & (later - 1)) return -1;
    int n = 0;
    while (!(later >> n & 1)) n++;
    return n;
}
/* what the line ASKED, a need or under `Proofs:`, says, and WHEN, or NULL */
const Node *said_by_line(Program *program, Word *asked, const Node **when) {
    const Node *line = one_line(promise_read(program, asked));
    *when = NULL;
    if (line && line->what == CALL && rule_place(line->word) >= 0) *when = line->at[decides_place(line->word)], line = line->at[rule_place(line->word)];
    return line;
}
const Node *with_result(const Word *asked, const Node *node, const Node *result) {
    const Node *places[9] = {0};
    if (asked->about_result) places[asked->takes - 1] = result;
    return node ? filled_in(node, places, asked->takes) : NULL;
}

/* ---- the things a goal and the facts speak of, each once, and what is known of them */
/* a number that is written, or worked out of such: with nothing unknown in it, a phrase is opened and worked out. A question is 1 or 0 */
static bool worked_number(const Node *node, double *number) {
    if (node->what == INTEGER || node->what == REAL) return *number = strtod(node->text, NULL), true;
    if (node->what != CALL || --steps_left < 0) return false;
    double a, b;
    Answers asks = node->word->answers;
    if (asks == ASKS_NOT) return worked_number(node->at[0], &a) && (*number = !a, true);
    if (asks == ASKS_AND || asks == ASKS_OR) return worked_number(node->at[0], &a) && worked_number(node->at[1], &b) && (*number = asks == ASKS_AND ? a && b : a || b, true);
    if (node->word->as_c) return node->length == 2 && strchr("+-*<>", *node->word->as_c) && worked_number(node->at[0], &a) && worked_number(node->at[1], &b)
        && is_whole(a) && is_whole(b) && worked_out(node->word->as_c, a, b, number);
    const Node *line = one_line(node->word);
    for (int p = 0; line && p < node->length; p++) if (!worked_number(node->at[p], &a)) return false;
    return line && worked_number(filled_in(line, (const Node *const *)node->at, node->word->takes), number);
}
static bool number_in(const Node *node, double *number) {
    steps_left = 200;
    return worked_number(node, number) && *number < EXACT && *number > -EXACT;
}
/* one of them is so: what LINE of FROM says of any values, its places; or, SETTLED, a fact about the values it names */
typedef struct { Known one[12]; int length; Word *from, *line; bool settled; } Said;
typedef struct { const Node *node; int at[8]; size_t mark; int is; /* 0 not known, 1 so, 2 not so */ Word *from; int because[12], reasons; } Thing;
typedef struct { Thing *things; int length, room, *found, places; List values, fresh; int steps, broken, broken_too; } World;
static World *world;
static Word *of_word;         /* the word whose lines are being proven: its body may be opened, no other */
static Program *program; /* and what it is of */

/* the kinds NODE can be of, or 0 when they are not sure: it is written, or what a word in C gives */
static Kinds sure_kinds(const Node *node) {
    if (node->what == INTEGER) return INT;
    if (node->what == REAL) return INT | FLOAT;
    if (node->what == STRING_VALUE) return TEXT;
    if (node->what == LIST_VALUE) return LIST;
    if (node->what == VARIABLE) return node->made_by ? sure_kinds(node->made_by) : 0;
    if (node->what != CALL || node->word->does != CCODE) return 0;
    Kinds kinds = 0;
    for (size_t v = 0; v < node->word->versions.length; v++) {
        const Version *version = node->word->versions.at[v];
        if (!version->gives && !version->gives_places) return 0;
        if (!version->gives_places) kinds |= gives(version);
        for (int p = 0; p < node->length; p++) { /* it gives the value of a place */
            if (!(version->gives_places & 1u << p)) continue;
            Kinds one = sure_kinds(node->at[p]);
            if (!one) return 0;
            kinds |= one;
        }
    }
    return kinds;
}
static void so(int n, bool truth, Word *from, const int *because, int reasons);
static bool asks_kind(const Thing *t) { return t->node->what == CALL && t->node->word->answers == ASKS_KIND && steady(t->node->word); }
/* what a known answer of what kind a value is says of another: a number is no text, a whole number is a number, and what is no number is
 * no whole number */
static void other_kind(int known, int other) {
    const Thing *k = &world->things[known], *o = &world->things[other];
    if (known == other || !k->is || !asks_kind(o) || k->at[0] != o->at[0]) return;
    Kinds is = k->node->word->asks, asked = o->node->word->asks;
    if (k->is == 1 && !(is & ~asked)) so(other, true, NULL, &known, 1);
    else if (k->is == 1 ? !(is & asked) : !(asked & ~is)) so(other, false, NULL, &known, 1);
}
static int new_thing(const Node *node, size_t mark, const int *at) {
    if (world->length == world->room) {
        Thing *more = take((world->room * 2 + 256) * sizeof *more);
        if (world->length) memcpy(more, world->things, world->length * sizeof *more);
        world->things = more, world->room = world->room * 2 + 256;
    }
    if (world->length * 2 >= world->places) {
        world->places = world->places * 2 + 1024, world->found = take(world->places * sizeof(int));
        for (int i = 0; i < world->length; i++) {
            size_t h = world->things[i].mark % world->places;
            while (world->found[h]) h = (h + 1) % world->places;
            world->found[h] = i + 1;
        }
    }
    Thing *made = &world->things[world->length];
    *made = (Thing){.node = node, .mark = mark};
    if (at) memcpy(made->at, at, sizeof made->at);
    size_t h = mark % world->places;
    while (world->found[h]) h = (h + 1) % world->places;
    int n = world->length++;
    world->found[h] = n + 1;
    if (node->what == CALL && node->word->answers == ASKS_KIND) { /* `"a" is a text` */
        Kinds sure = BASE(sure_kinds(node->at[0])), asked = node->word->asks;
        if (sure && (!(sure & ~asked) || !(sure & asked))) so(n, sure & asked, NULL, NULL, 0);
        for (int k = 0; at && k < n && asks_kind(&world->things[n]); k++) if (asks_kind(&world->things[k])) other_kind(k, n);
    }
    return n;
}
static bool asks_of_two(const Word *word) { return word->answers == ASKS_AND || word->answers == ASKS_OR; }
/* the number of NODE among the things spoken of, or -1 when it is new and only LOOKing */
static int thing_of(const Node *node, const int *places, bool look) {
    if (node->what == VARIABLE && places && node->variable < 9) return places[node->variable];
    bool plain = node->what == VARIABLE || node->what == INTEGER || node->what == REAL || node->what == STRING_VALUE;
    int at[8] = {0};
    size_t mark = node->what * 31u;
    if (node->what == CALL && node->length <= 8 && !node->naming && steady(node->word)) {
        mark += (uintptr_t)node->word >> 4;
        for (int i = 0; i < node->length; i++) {
            at[i] = thing_of(node->at[i], places, look);
            if (at[i] < 0) return -1;
            mark = mark * 1000003 + at[i];
        }
    } else if (plain) {
        if (node->what == VARIABLE) mark += node->variable;
        else for (const char *c = node->text; *c; c++) mark = mark * 33 + (unsigned char)*c;
    } else return look ? -1 : new_thing(node, mark + world->length, NULL); /* never the same as another */
    for (size_t h = world->places ? mark % world->places : 0; world->places && world->found[h]; h = (h + 1) % world->places) {
        const Thing *t = &world->things[world->found[h] - 1];
        if (t->mark != mark || t->node->what != node->what) continue;
        if (node->what == VARIABLE ? t->node->variable == node->variable : node->what != CALL ? !strcmp(t->node->text, node->text) : t->node->word == node->word && !memcmp(t->at, at, sizeof at)) return world->found[h] - 1;
    }
    if (look) return -1;
    if (node->what == CALL && places) { /* written with what its places stand for */
        Node *made = take(sizeof *made);
        *made = *node, made->at = take(node->length * sizeof *made->at);
        for (int i = 0; i < node->length; i++) made->at[i] = (Node *)world->things[at[i]].node;
        node = made;
    }
    return new_thing(node, mark, at);
}
static int thing(const Node *node) { return thing_of(node, NULL, false); }
static bool is_question(const Node *node) { return node->what == CALL && (node->word->answers != ASKS_NOTHING || compares(node->word)); }
static void add_value(int n) {
    for (size_t i = 0; i < world->values.length; i++) if ((intptr_t)world->values.at[i] == n) return;
    push(&world->values, (void *)(intptr_t)n);
}
static void add_values(const Node *node) { /* what a question is about */
    for (int i = 0; node->what == CALL && i < node->length; i++) {
        if (node->at[i]->what == BLOCK) continue;
        if (!is_question(node->at[i])) add_value(thing(node->at[i]));
        add_values(node->at[i]);
    }
}
static void so(int n, bool truth, Word *from, const int *because, int reasons) {
    Thing *t = &world->things[n];
    int is = truth ? 1 : 2;
    if (t->is == is || world->broken >= 0) return;
    if (t->is) { /* both so and not so */
        world->broken = n;
        t = &world->things[world->broken_too = new_thing(t->node, 0, NULL)];
    }
    t->is = is, t->from = from, t->reasons = reasons;
    if (reasons) memcpy(t->because, because, reasons * sizeof *because);
    if (world->broken < 0) push(&world->fresh, (void *)(intptr_t)n);
}
static bool matches(const Node *pattern, int n, int *places) { /* no PLACES: the thing itself */
    if (!places) return thing_of(pattern, NULL, true) == n;
    if (pattern->what == VARIABLE) return places[pattern->variable] < 0 ? (places[pattern->variable] = n, true) : places[pattern->variable] == n;
    const Thing *t = &world->things[n];
    if (pattern->what != t->node->what) return false;
    if (pattern->what != CALL) return thing_of(pattern, NULL, true) == n;
    if (pattern->word != t->node->word || t->node->naming) return false;
    for (int i = 0; i < pattern->length; i++) if (!matches(pattern->at[i], t->at[i], places)) return false;
    return true;
}
static const Node *open_part(const Node *pattern, const int *places, bool call) { /* a part of it not known yet: a phrase, or a place */
    for (int i = 0; places && pattern->what == CALL && i < pattern->length; i++) {
        const Node *part = pattern->at[i], *inside;
        if (part->what == VARIABLE && !call && places[part->variable] < 0) return part;
        if (part->what == CALL && (inside = open_part(part, places, false))) return call ? part : inside;
    }
    return NULL;
}
/* all but the answer LAST are known not to be so, or, in SAME, are that one again */
static void follows(const Said *said, int last, unsigned same, int *places, const int *because, int reasons) {
    if (--world->steps < 0 || world->broken >= 0) return;
    const Node *node = said->one[last].node, *open = open_part(node, places, true);
    int before[9];
    if (open || (open = open_part(node, places, false))) {
        memcpy(before, places, sizeof before);
        for (int i = 0; open->what == CALL ? i < world->length : i < (int)world->values.length; i++) {
            if (matches(open, open->what == CALL ? i : (int)(intptr_t)world->values.at[i], places)) follows(said, last, same, places, because, reasons);
            memcpy(places, before, sizeof before);
        }
        return;
    }
    for (int i = 0; i < node->length; i++) if (thing_of(node->at[i], places, true) < 0) return; /* of something nobody speaks of */
    int n = thing_of(node, places, false);
    for (int o = 0; o < said->length; o++) if (same & 1u << o && thing_of(said->one[o].node, places, true) != n) return;
    if (world->things[n].is == (said->one[last].truth ? 1 : 2)) return;
    if (said->from && said->from != of_word && !usable(said->from)) return;
    so(n, said->one[last].truth, said->from, because, reasons);
}
static void rest_of(const Said *said, int next, int from, int last, unsigned same, int *places, int *because, int reasons, List *const *known) {
    while (next < said->length && (next == from || next == last)) next++;
    if (next == said->length) { follows(said, last, same, places, because, reasons); return; }
    const Known *one = &said->one[next];
    if (one->truth == said->one[last].truth && one->node->word == said->one[last].node->word) rest_of(said, next + 1, from, last, same | 1u << next, places, because, reasons, known);
    int before[9];
    if (places) memcpy(before, places, sizeof before);
    for (size_t i = 0; i < known[next]->length && world->broken < 0 && world->steps > 0; i++) {
        int n = (int)(intptr_t)known[next]->at[i];
        world->steps--;
        if (matches(one->node, n, places)) because[reasons] = n, rest_of(said, next + 1, from, last, same, places, because, reasons + 1, known);
        if (places) memcpy(places, before, sizeof before);
    }
}
static bool add_answers(Said *said, const Node *node, bool truth) { /* `C when both P and Q` is C, or not P, or not Q */
    Known f = plain_known(node, truth);
    if (f.node->what == CALL && ((f.node->word->answers == ASKS_AND && !f.truth) || (f.node->word->answers == ASKS_OR && f.truth)))
        return add_answers(said, f.node->at[0], f.truth) && add_answers(said, f.node->at[1], f.truth);
    if (said->length == 12 || f.node->what != CALL) return false;
    said->one[said->length++] = f;
    return true;
}
/* every line under a `Proofs:` that may be used here */
static void speak_of(const Node *node, List *spoken) {
    if (node->what == CALL) {
        for (size_t i = 0; i < spoken->length; i++) if (spoken->at[i] == node->word) goto parts;
        push(spoken, node->word);
    }
parts:
    for (int i = 0; i < node->length; i++) if (node->at[i]->what != BLOCK) speak_of(node->at[i], spoken);
}
/* SPOKEN has the words of a goal and its facts: the lines of LINES that are theirs, and of the words those lines speak of. What
 * another word says of itself would only be said of values nobody asked it of */
static List lines_of_spoken(const List *lines, List *spoken) {
    List here = {0};
    bool *used = take(lines->length + 1);
    for (size_t w = 0; w < spoken->length; w++)
        for (size_t i = 0; i < lines->length; i++) {
            const Said *said = lines->at[i];
            if (used[i] || said->from != spoken->at[w]) continue;
            used[i] = true;
            for (int o = 0; o < said->length; o++) speak_of(said->one[o].node, spoken);
        }
    for (size_t i = 0; i < lines->length; i++) if (used[i]) push(&here, lines->at[i]);
    return here;
}
static List lines_to_use(bool opened) {
    static List all;
    static const Program *of;
    if (of != program) {
        of = program, all = (List){0};
        for (size_t w = 0; w < program->words.length; w++) {
            Word *from = program->words.at[w];
            if (block_places(from)) continue; /* what it says holds in the lines under it, not here */
            for (size_t i = 0; i < promises(from)->length; i++) {
                Word *line = from->promises.at[i];
                const Node *when, *says = said_by_line(program, line, &when), *call = call_of(from);
                Said *said = take(sizeof *said);
                said->from = from, said->line = line;
                if (!says || line->of_body || !add_answers(said, with_result(line, says, call), true) || (when && !add_answers(said, with_result(line, when, call), false))) continue;
                bool fine = true;
                for (size_t n = 0; n < needs_asked(from)->length; n++) { /* what is proven of a word holds where its needs do */
                    const Node *on, *need = said_by_line(program, from->needed.at[n], &on);
                    fine &= need && !on && add_answers(said, need, false);
                }
                if (fine) push(&all, said);
            }
        }
    }
    List here = {0};
    for (size_t i = 0; i < all.length; i++) {
        const Said *said = all.at[i];
        /* its own: those proven so far; and those about what it gives, for a call of itself in its lines, which ended before this one does */
        if (said->from == of_word && !said->line->proven && (opened || !said->line->about_result || said->line->why_not || of_word->proving->of_itself)) continue;
        push(&here, (void *)said);
    }
    return here;
}
static void used_for(int n) {
    Thing *t = &world->things[n];
    if (!t->is) return;
    t->is = 0; /* once */
    if (t->from && t->from != of_word) {
        List *uses = &now_proving()->uses;
        bool known = false;
        for (size_t u = 0; u < uses->length; u++) known |= uses->at[u] == t->from;
        if (!known) push(uses, t->from);
    }
    for (int i = 0; i < t->reasons; i++) used_for(t->because[i]);
}
static bool shown_one(Known goal, const List *facts) {
    World here = {.steps = MOST_FOLLOWED, .broken = -1}, *outer = world;
    world = &here;
    const Node *body = of_word ? one_line(of_word) : NULL;
    if (body && calls(body, of_word)) body = NULL;
    List all = lines_to_use(body != NULL), spoken = {0};
    speak_of(goal.node, &spoken);
    if (body) speak_of(body, &spoken);
    for (size_t f = 0; f < facts->length; f++) {
        const Known *known = facts->at[f];
        speak_of(known->node, &spoken);
        if (known->when) speak_of(known->when, &spoken);
    }
    List said = lines_of_spoken(&all, &spoken);
    for (size_t f = 0; f <= facts->length; f++) {
        const Known *known = f ? facts->at[f - 1] : &goal;
        if (known->when) { /* so only when something else is */
            Said *one = take(sizeof *one);
            one->settled = true;
            if (add_answers(one, known->node, known->truth) && add_answers(one, known->when, false)) push(&said, one);
            add_values(known->when);
        }
        add_values(known->node);
        if (!known->when) so(thing(known->node), f ? known->truth : !known->truth, NULL, NULL, 0);
    }
    for (size_t i = 0; i < said.length; i++) /* the numbers the lines speak of */
        for (int o = 0; o < ((const Said *)said.at[i])->length; o++) {
            const Node *node = ((const Said *)said.at[i])->one[o].node;
            for (int p = 0; p < node->length; p++) if (node->at[p]->what == INTEGER) add_value(thing(node->at[p]));
        }
    List signs = {0};
    for (size_t w = 0; w < program->words.length; w++) {
        Word *word = program->words.at[w];
        if (compares(word)) push(&signs, word);
    }
    for (size_t i = 0; i < here.values.length; i++) /* what numbers that are written say of each other */
        for (size_t j = 0; j < here.values.length; j++) {
            Node *pair[2] = {(Node *)here.things[(intptr_t)here.values.at[i]].node, (Node *)here.things[(intptr_t)here.values.at[j]].node};
            double a, b;
            if (!number_in(pair[0], &a) || !number_in(pair[1], &b)) continue;
            for (size_t w = 0; w < signs.length; w++) {
                Word *word = signs.at[w];
                Node *call = take(sizeof *call);
                *call = (Node){.what = CALL, .word = word, .length = 2, .at = take(sizeof pair)};
                memcpy(call->at, pair, sizeof pair);
                bool itself = word->as_c[1] == '=';
                so(thing(call), (*word->as_c == '<' ? a < b : a > b) || (itself && a == b), NULL, NULL, 0);
            }
        }
    for (size_t i = 0; i < said.length; i++) { /* what always holds */
        const Said *one = said.at[i];
        int places[9];
        memset(places, -1, sizeof places);
        if (one->length == 1) follows(one, 0, 0, one->settled ? NULL : places, NULL, 0);
    }
    for (size_t next = 0; next < here.fresh.length && here.broken < 0 && here.steps > 0; next++) {
        int n = (int)(intptr_t)here.fresh.at[next];
        const Node *node = here.things[n].node;
        bool truth = here.things[n].is == 1;
        if (node->what != CALL) continue;
        if (asks_kind(&here.things[n])) for (int k = 0, last = here.length; k < last; k++) other_kind(n, k);
        if (asks_of_two(node->word)) {
            bool both = (node->word->answers == ASKS_AND) == truth;
            Known one = plain_known(node->at[0], truth), other = plain_known(node->at[1], truth);
            int a = thing(one.node), b = thing(other.node);
            if (both) so(a, one.truth, NULL, &n, 1), so(b, other.truth, NULL, &n, 1);
            else { /* one of them is so: a line of its own */
                Said *either = take(sizeof *either);
                *either = (Said){.one = {one, other}, .length = 2, .settled = true};
                for (int k = 0; k < 2; k++) {
                    int not = k ? b : a, because[2] = {n, not};
                    if (here.things[not].is == (either->one[k].truth ? 2 : 1)) so(k ? a : b, either->one[1 - k].truth, NULL, because, 2);
                }
                push(&said, either);
            }
        }
        if (body && node->word == of_word) { /* its own body, opened */
            Known f = plain_known(filled_in(body, (const Node *const *)node->at, node->word->takes), truth);
            add_values(f.node), so(thing(f.node), f.truth, NULL, &n, 1);
        }
        if (body) { /* and closed again */
            Known f = plain_known(body, true);
            int places[9];
            memset(places, -1, sizeof places);
            Node closed = {.what = CALL, .word = of_word, .length = of_word->takes, .at = call_of(of_word)->at};
            bool all = f.node->what == CALL && matches(f.node, n, places);
            for (int p = 0; all && p < closed.length; p++) all = places[p] >= 0;
            if (all) so(thing_of(&closed, places, false), truth == f.truth, NULL, &n, 1);
        }
        for (size_t i = 0; i < said.length && here.broken < 0; i++) {
            const Said *line = said.at[i];
            for (int from = 0; from < line->length && line->length > 1; from++) {
                if (line->one[from].node->word != node->word || line->one[from].truth == truth) continue;
                List lists[12] = {0}, *known[12];
                for (int o = 0; o < line->length; o++) { /* what is known not to be so, up to this one */
                    known[o] = &lists[o];
                    if (o != from && line->length > 2) for (size_t k = 0; k <= next; k++) {
                        int m = (int)(intptr_t)here.fresh.at[k];
                        if (here.things[m].node->what == CALL && here.things[m].node->word == line->one[o].node->word && here.things[m].is == (line->one[o].truth ? 2 : 1)) push(&lists[o], (void *)(intptr_t)m);
                    }
                }
                for (int last = 0; last < line->length; last++) {
                    if (last == from) continue;
                    int places[9], because[12] = {n};
                    memset(places, -1, sizeof places);
                    if (matches(line->one[from].node, n, line->settled ? NULL : places)) rest_of(line, 0, from, last, 0, line->settled ? NULL : places, because, 1, known);
                }
            }
        }
    }
    bool holds = here.broken >= 0;
    if (holds) used_for(here.broken), used_for(here.broken_too);
    world = outer;
    return holds;
}
static bool each_shown(Known goal, const List *facts) {
    goal = plain_known(goal.node, goal.truth);
    if (goal.node->what == CALL && asks_of_two(goal.node->word) && (goal.node->word->answers == ASKS_AND) == goal.truth)
        return each_shown((Known){goal.node->at[0], goal.truth, NULL}, facts) && each_shown((Known){goal.node->at[1], goal.truth, NULL}, facts);
    double answer;
    return (number_in(goal.node, &answer) && (answer != 0) == goal.truth) || shown_one(goal, facts);
}
/* whether GOAL follows from FACTS, in the lines of WORD (NULL for the program's) */
bool shown(Program *of, Word *word, Known goal, const List *facts) {
    Word *before = of_word;
    of_word = word, program = of;
    bool holds = each_shown(goal, facts);
    of_word = before;
    return holds;
}
