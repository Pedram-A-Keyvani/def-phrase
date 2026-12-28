/* What a def promises, a line under its `Proofs:`, is asked where the def is used, as the program runs.
 * Here is what needs no asking: the compiler tells that a line holds from the numbers written, the
 * numbers a loop goes through, the questions asked before the line, and what the def the line is in
 * promises itself. What it cannot tell is AT_RUN: it never guesses. */
#include "inside.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* the word of a question for each line under `Proofs:`, its places the def's own */
const List *promises(Word *word) {
    for (size_t i = word->promises.length; i < word->proofs.length; i++) {
        Line *proof = word->proofs.at[i], *line = take(sizeof *line);
        *line = *word->line, line->below = (List){0};
        push(&line->below, proof);
        Word *asked = take(sizeof *asked);
        *asked = *word;
        asked->line = line, asked->promise_of = word, asked->number = -1, asked->body = NULL, asked->thinness = 0;
        asked->proofs = asked->promises = asked->changed = (List){0};
        push(&word->promises, asked);
    }
    return &word->promises;
}

/* where a part of a line is: in the word being written (NULL), or in the body of a word it calls,
 * whose places are what the call gives them; RESULT is the call itself, for what the word promises of it */
typedef struct Within { const struct Within *outer; Node *const *given; int takes; const Node *result; } Within;
typedef struct { double low, high; bool over_low, under_high; /* the end itself is not one of them */ bool whole; } Reach;
static const Reach any_number = {-INFINITY, INFINITY, false, false, false};
static struct { const Types *types; const Instance *in; const List *held; Word *own; int steps; int asking[16], depth; } now;
enum { MOST_STEPS = 2000 };
#define EXACT 9007199254740992.0 /* 2^53: past it a double is not each whole number */

static Reach reach_of(const Node *node, const Within *in);

/* what a place stands for, as far as it is known here */
static const Node *stands_for(const Node *node, const Within **in) {
    while (node->what == VARIABLE && *in && (node->variable < (*in)->takes || (node->variable == (*in)->takes && (*in)->result)))
        node = node->variable < (*in)->takes ? (*in)->given[node->variable] : (*in)->result, *in = (*in)->outer;
    return node;
}
/* the one line a word is, when that line is its value */
static const Node *one_line(const Word *word) {
    if (word->does != TREE || !word->body || word->body->lines.length != 1 || changed_places(word)) return NULL;
    const Statement *s = word->body->lines.at[0];
    return s->question || s->block.length || !s->node || (s->node->what == CALL && s->node->naming) ? NULL : s->node;
}

static double lesser(double a, double b) { return a < b ? a : b; }
static double greater(double a, double b) { return a > b ? a : b; }
static double size_of(double a) { return a < 0 ? -a : a; }
/* the whole number at or below A, which is at most 2^53 either way */
static double below(double a) { double w = (double)(int64_t)a; return w > a ? w - 1 : w; }
static Reach tidy(Reach r) {
    if (r.low > EXACT) r.low = EXACT, r.over_low = false;
    if (r.high < -EXACT) r.high = -EXACT, r.under_high = false;
    if (!(r.low >= -EXACT)) r.low = -INFINITY, r.over_low = false;
    if (!(r.high <= EXACT)) r.high = INFINITY, r.under_high = false;
    if (!r.whole) return r;
    if (isfinite(r.low)) r.low = r.over_low ? below(r.low) + 1 : -below(-r.low);
    if (isfinite(r.high)) r.high = r.under_high ? -below(-r.high) - 1 : below(r.high);
    r.over_low = r.under_high = false;
    return r;
}
static Reach either_of(Reach a, Reach b) {
    Reach r = a;
    if (b.low < a.low) r.low = b.low, r.over_low = b.over_low;
    else if (b.low == a.low) r.over_low = a.over_low && b.over_low;
    if (b.high > a.high) r.high = b.high, r.under_high = b.under_high;
    else if (b.high == a.high) r.under_high = a.under_high && b.under_high;
    r.whole = a.whole && b.whole;
    return r;
}
/* ---- the signs of C, of two numbers and of what two numbers can be: a word is one of them by its `answers` line */
bool worked_out(const char *sign, double a, double b, double *out) {
    bool or_same = sign[1] == '=';
    switch (*sign) {
    case '+': return *out = a + b, true;
    case '-': return *out = a - b, true;
    case '*': return *out = a * b, true;
    case '/': return b != 0 && (*out = a / b, true);
    case '%': return b != 0 && size_of(a) <= EXACT && size_of(b) <= EXACT && a == below(a) && b == below(b) && (*out = (double)((int64_t)a % (int64_t)b), true);
    case '<': return *out = or_same ? a <= b : a < b, true;
    case '>': return *out = or_same ? a >= b : a > b, true;
    }
    return false;
}
static Reach between(char sign, Reach a, Reach b) {
    Reach r = {.whole = a.whole && b.whole};
    if (sign == '%') { /* it has the sign of A and is nearer to 0 than B */
        double most = greater(size_of(b.low), size_of(b.high)) - 1;
        return tidy((Reach){a.low >= 0 ? 0 : -most, a.high <= 0 ? 0 : most, false, false, true});
    }
    if (sign == '/') return a.low >= 0 && b.low >= 0 ? (Reach){0, INFINITY, false, false, false} : any_number; /* by 0 is an error */
    if (sign == '*') {
        double ends[4] = {a.low * b.low, a.low * b.high, a.high * b.low, a.high * b.high};
        r.low = INFINITY, r.high = -INFINITY;
        for (int i = 0; i < 4; i++) {
            if (isnan(ends[i])) return (Reach){-INFINITY, INFINITY, false, false, r.whole};
            r.low = lesser(r.low, ends[i]), r.high = greater(r.high, ends[i]);
        }
    } else if (sign == '+') r.low = a.low + b.low, r.high = a.high + b.high;
    else r.low = a.low - b.high, r.high = a.high - b.low;
    return tidy(r);
}

/* every number a loop goes through, when what it is given is the numbers from one to another */
static Reach gone_through(const Node *node, const Within *in) {
    if (--now.steps < 0) return any_number;
    node = stands_for(node, &in);
    if (node->what != CALL || node->naming) return any_number;
    const Word *word = node->word;
    if (word->first_place && word->last_place) {
        Reach r = either_of(reach_of(node->at[word->first_place - 1], in), reach_of(node->at[word->last_place - 1], in));
        r.whole = true;
        return tidy(r);
    }
    const Node *line = one_line(word);
    return line ? gone_through(line, &(Within){in, node->at, word->takes, NULL}) : any_number;
}
/* the numbers the lines set the name N to, all of them together */
static void set_in_lines(const List *lines, int n, Reach *all, bool *some);
static void set_in_node(const Node *node, int n, Reach *all, bool *some) {
    if (!node) return;
    if (node->what == CALL) {
        const Word *word = node->word;
        Reach to = any_number;
        bool here = node->naming && node->at[node->naming - 1]->variable == n;
        if (here && word->sets_name && word->set_from >= 0) to = reach_of(node->at[word->set_from], NULL);
        else if (here && word->sets_name)
            for (int p = 0; p < word->takes; p++) {
                if (p == node->naming - 1 || later_places(word) & 1u << p) continue;
                to = gone_through(node->at[p], NULL);
                break;
            }
        for (int p = 0; p < word->takes; p++) here |= changed_places(word) & 1u << p && node->at[p]->what == VARIABLE && node->at[p]->variable == n;
        if (here) *all = *some ? either_of(*all, to) : to, *some = true;
    }
    for (int i = 0; i < node->length; i++) set_in_node(node->at[i], n, all, some);
    set_in_lines(&node->block, n, all, some);
}
static void set_in_lines(const List *lines, int n, Reach *all, bool *some) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        set_in_node(s->node, n, all, some);
        set_in_lines(&s->block, n, all, some);
    }
}

static const char *turned(const char *sign) { return !strcmp(sign, "<") ? ">=" : !strcmp(sign, ">=") ? "<" : !strcmp(sign, ">") ? "<=" : ">"; }
static const char *swapped(const char *sign) { return !strcmp(sign, "<") ? ">" : !strcmp(sign, ">=") ? "<=" : !strcmp(sign, ">") ? "<" : ">="; }
static bool compares(const Node *node) { return node->word->as_c && strchr("<>", *node->word->as_c); }
/* R, the numbers the name N of HOME can be, when what NODE asks is TRUTH */
static void narrowed(Reach *r, int n, const Within *home, const Node *node, const Within *in, bool truth) {
    if (--now.steps < 0) return;
    node = stands_for(node, &in);
    if (node->what != CALL || node->naming) return;
    const Word *word = node->word;
    if (word->answers == ASKS_NOT) { narrowed(r, n, home, node->at[0], in, !truth); return; }
    if ((word->answers == ASKS_AND && truth) || (word->answers == ASKS_OR && !truth)) {
        narrowed(r, n, home, node->at[0], in, truth), narrowed(r, n, home, node->at[1], in, truth);
        return;
    }
    if (compares(node))
        for (int side = 0; side < 2; side++) {
            const Within *there = in;
            const Node *name = stands_for(node->at[side], &there);
            if (name->what != VARIABLE || there != home || name->variable != n) continue;
            const char *sign = truth ? word->as_c : turned(word->as_c);
            if (side) sign = swapped(sign);
            Reach other = reach_of(node->at[1 - side], in);
            bool itself = sign[1] == '=';
            if (*sign == '<' && (other.high < r->high || (other.high == r->high && !itself))) r->high = other.high, r->under_high = !itself || other.under_high;
            if (*sign == '>' && (other.low > r->low || (other.low == r->low && !itself))) r->low = other.low, r->over_low = !itself || other.over_low;
        }
    const Node *line = one_line(word);
    if (line) narrowed(r, n, home, line, &(Within){in, node->at, word->takes, NULL}, truth);
}
static bool about_changed(const Node *node, unsigned changed) {
    if (node->what == VARIABLE) return node->variable < 8 && changed & 1u << node->variable;
    for (int i = 0; i < node->length; i++)
        if (about_changed(node->at[i], changed)) return true;
    return false;
}
/* the line of WORD's promise I that is, or is not, about what it gives; NULL when it is the other, or about a name the word changes */
static const Node *known_line(const Word *word, size_t i, bool result) {
    const Word *asked = word->promises.at[i];
    const Node *line = asked->body && asked->about_result == result ? one_line(asked) : NULL;
    return line && !about_changed(line, changed_places(word)) ? line : NULL;
}
/* the numbers a name of the word being written can be */
static Reach reach_of_name(int n) {
    const Scope *scope = &now.in->body->scope;
    const Global *global = global_of(scope, n);
    for (int i = 0; i < now.depth; i++)
        if (now.asking[i] == n) return any_number;
    if (now.depth == 16) return any_number;
    now.asking[now.depth++] = n;
    Reach r = any_number;
    if (n >= scope->parameters && (!global || global->fixed)) {
        /* the lines that set it ran before the questions asked here, so they are told without those */
        const Instance *here = now.in;
        const List *held = now.held;
        Word *own = now.own;
        int depth = now.depth;
        int at = n;
        if (global) { /* set by one line of the program */
            now.in = now.types->instances.at[0], now.own = NULL, now.depth = 0, at = -1;
            const Scope *program = &now.in->body->scope;
            for (size_t g = 0; g < program->names.length; g++)
                if (global_of(program, g) == global) at = g;
        }
        now.held = NULL;
        bool some = false;
        if (at >= 0) set_in_lines(&now.in->body->lines, at, &r, &some);
        now.in = here, now.held = held, now.own = own, now.depth = depth;
    }
    r.whole = (global ? global->kinds : now.in->variables[n]) == INT;
    r = tidy(r);
    for (size_t i = 0; now.held && i < now.held->length; i++) {
        const Held *held = now.held->at[i];
        narrowed(&r, n, NULL, held->node, NULL, held->truth);
    }
    for (size_t i = 0; now.own && i < now.own->promises.length; i++) {
        const Node *line = known_line(now.own, i, false);
        if (line) narrowed(&r, n, NULL, line, NULL, true);
    }
    now.depth--;
    return tidy(r);
}
static Reach reach_of(const Node *node, const Within *in) {
    if (--now.steps < 0) return any_number;
    node = stands_for(node, &in);
    if (node->what == INTEGER || node->what == REAL) {
        double number = strtod(node->text, NULL);
        return tidy((Reach){number, number, false, false, node->what == INTEGER});
    }
    if (node->what == VARIABLE) return in ? any_number : reach_of_name(node->variable);
    if (node->what != CALL || node->naming) return any_number;
    const Word *word = node->word;
    if (word->as_c && !compares(node)) return between(*word->as_c, reach_of(node->at[0], in), reach_of(node->at[1], in));
    if (word->does == CCODE) { /* `A if QUESTION otherwise B` is one of its places */
        unsigned gives = 0;
        for (size_t v = 0; v < word->versions.length; v++) {
            const Version *version = word->versions.at[v];
            if (!version->gives_places || version->gives) return any_number;
            gives |= version->gives_places;
        }
        Reach r = any_number;
        bool some = false;
        for (int p = 0; p < word->takes; p++)
            if (gives & 1u << p) {
                Reach one = reach_of(node->at[p], in);
                r = some ? either_of(r, one) : one, some = true;
            }
        return r;
    }
    const Node *line = one_line(word);
    Reach r = line ? reach_of(line, &(Within){in, node->at, word->takes, NULL}) : any_number;
    if (!in && kinds_of(now.in, node) == INT) r.whole = true;
    for (size_t i = 0; i < word->promises.length; i++) { /* what it promises of what it gives */
        const Node *promise = known_line(word, i, true);
        const Within of = {in, node->at, word->takes, NULL};
        if (promise) narrowed(&r, word->takes, &of, promise, &of, true);
    }
    return tidy(r);
}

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
    if (--now.steps < 0 || (node->what == CALL && !same_each_time(node->word, depth))) return false;
    for (int i = 0; i < node->length; i++)
        if (!node_same_each_time(node->at[i], depth)) return false;
    return lines_same_each_time(&node->block, depth);
}
static bool same_each_time(const Word *word, int depth) {
    if (word->does == CCODE) return !word->outside;
    if (depth > 6 || !word->body || word->outside) return false;
    for (size_t n = 0; n < word->body->scope.names.length; n++)
        if (global_of(&word->body->scope, n)) return false;
    return lines_same_each_time(&word->body->lines, depth + 1);
}
/* whether two parts of lines are the same thing; a list can change with no line that sets its name, so it never is */
static bool same(const Node *a, const Within *in_a, const Node *b, const Within *in_b) {
    if (--now.steps < 0) return false;
    a = stands_for(a, &in_a), b = stands_for(b, &in_b);
    if (a->what != b->what) return false;
    if (a->what == INTEGER || a->what == REAL || a->what == STRING_VALUE) return !strcmp(a->text, b->text);
    if (a->what == VARIABLE) {
        if (in_a || in_b || a->variable != b->variable) return false;
        const Global *global = global_of(&now.in->body->scope, a->variable);
        Kinds kinds = global ? global->kinds : now.in->variables[a->variable];
        return kinds && !(kinds & ~(NOTHING | BOOL | INT | FLOAT | TEXT));
    }
    if (a->what != CALL || a->word != b->word || a->naming || b->naming || !same_each_time(a->word, 0)) return false;
    for (int i = 0; i < a->length; i++)
        if (!same(a->at[i], in_a, b->at[i], in_b)) return false;
    return true;
}
/* what QUESTION is, when what FACT asks is TRUTH */
static Answer told_by(const Node *fact, const Within *in, bool truth, const Node *question, const Within *there) {
    if (same(fact, in, question, there)) return truth ? YES : NO;
    fact = stands_for(fact, &in);
    if (now.steps < 0 || fact->what != CALL || fact->naming) return AT_RUN;
    Answers answers = fact->word->answers;
    if (answers == ASKS_NOT) return told_by(fact->at[0], in, !truth, question, there);
    if ((answers == ASKS_AND && truth) || (answers == ASKS_OR && !truth)) {
        Answer one = told_by(fact->at[0], in, truth, question, there);
        return one != AT_RUN ? one : told_by(fact->at[1], in, truth, question, there);
    }
    const Node *line = one_line(fact->word);
    return line ? told_by(line, &(Within){in, fact->at, fact->word->takes, NULL}, truth, question, there) : AT_RUN;
}
static Answer answer_to(const Node *node, const Within *in) {
    if (--now.steps < 0) return AT_RUN;
    Answer told = AT_RUN;
    for (size_t i = 0; now.held && i < now.held->length && told == AT_RUN; i++) told = told_by(((Held *)now.held->at[i])->node, NULL, ((Held *)now.held->at[i])->truth, node, in);
    for (size_t i = 0; now.own && i < now.own->promises.length && told == AT_RUN; i++) {
        const Node *line = known_line(now.own, i, false);
        if (line) told = told_by(line, NULL, true, node, in);
    }
    if (told != AT_RUN) return told;
    node = stands_for(node, &in);
    if (node->what != CALL || node->naming) return AT_RUN;
    for (int n = 0; n < node->length; n++) { /* what a word it asks about promises of what it gives */
        const Within *there = in;
        const Node *of = stands_for(node->at[n], &there);
        if (of->what != CALL || of->naming || of->word->does != TREE) continue;
        for (size_t i = 0; i < of->word->promises.length && told == AT_RUN; i++) {
            const Node *promise = known_line(of->word, i, true);
            if (promise) told = told_by(promise, &(Within){there, of->at, of->word->takes, of}, true, node, in);
        }
    }
    if (told != AT_RUN) return told;
    const Word *word = node->word;
    if (word->answers == ASKS_NOT) {
        Answer a = answer_to(node->at[0], in);
        return a == YES ? NO : a == NO ? YES : a;
    }
    if (word->answers == ASKS_AND || word->answers == ASKS_OR) {
        Answer a = answer_to(node->at[0], in), b = answer_to(node->at[1], in), settles = word->answers == ASKS_AND ? NO : YES;
        return a == settles || b == settles ? settles : a == b ? a : AT_RUN;
    }
    if (compares(node)) {
        Reach a = reach_of(node->at[0], in), b = reach_of(node->at[1], in);
        if (*word->as_c == '>') { Reach c = a; a = b, b = c; } /* A < B, or A <= B */
        bool itself = word->as_c[1] == '=';
        if (a.high < b.low || (a.high == b.low && isfinite(a.high) && (itself || a.under_high || b.over_low))) return YES;
        if (b.high < a.low || (b.high == a.low && isfinite(a.low) && (!itself || b.under_high || a.over_low))) return NO;
        return AT_RUN;
    }
    const Node *line = one_line(word);
    return line ? answer_to(line, &(Within){in, node->at, word->takes, NULL}) : AT_RUN;
}
bool surely_holds(const Types *types, const Instance *in, const List *held, Word *asked, Node *const *given) {
    const Node *line = one_line(asked);
    if (!line) return false;
    now.types = types, now.in = in, now.held = held, now.own = in->word, now.steps = MOST_STEPS, now.depth = 0;
    return answer_to(line, &(Within){NULL, given, asked->takes, NULL}) == YES;
}
/* whether what the word being written gives with NODE holds to ASKED, a line about the result */
bool result_holds(const Types *types, const Instance *in, const List *held, Word *asked, Node *node) {
    const Node *line = one_line(asked);
    if (!line || !node || about_changed(line, changed_places(in->word))) return false;
    Node places[8], *given[8];
    for (int n = 0; n + 1 < asked->takes; n++) places[n] = (Node){.what = VARIABLE, .variable = n, .text = in->word->names[n]}, given[n] = &places[n];
    given[asked->takes - 1] = node;
    return surely_holds(types, in, held, asked, given);
}

/* ---- `def-phrase proofs` */
static int by_line(const void *a, const void *b) {
    const Line *one = *(const Line *const *)a, *other = *(const Line *const *)b;
    int files = strcmp(one->file, other->file);
    return files ? files : one->number - other->number;
}
static bool same_line(const Line *a, const Line *b) { return a == b || (a && b && a->number == b->number && !strcmp(a->file, b->file)); }
static void add_line(List *lines, const Line *line) {
    for (size_t i = 0; i < lines->length; i++)
        if (same_line(lines->at[i], line)) return;
    push(lines, (void *)line);
}
char *report_proofs(const Program *program) {
    Text out = {0};
    add(&out, "%s", "");
    List proofs = {0};
    for (size_t w = 0; w < program->words.length; w++) { /* those of the file, used or not, then those its lines use */
        const Word *word = program->words.at[w];
        for (size_t i = 0; word->line->source == program->top && i < word->proofs.length; i++) add_line(&proofs, word->proofs.at[i]);
    }
    if (proofs.length) qsort(proofs.at, proofs.length, sizeof *proofs.at, by_line);
    size_t own = proofs.length;
    for (size_t i = 0; i < program->told_of.length; i++) {
        const Told *told = program->told_of.at[i];
        if (told->use && told->use->source == program->top) add_line(&proofs, told->proof);
    }
    if (proofs.length > own) qsort(proofs.at + own, proofs.length - own, sizeof *proofs.at, by_line);
    for (size_t p = 0; p < proofs.length; p++) {
        const Line *proof = proofs.at[p];
        if (p >= own) add(&out, "%s, ", proof->file);
        add(&out, "line %d: %s\n", proof->number, proof->text);
        List uses = {0};
        bool result = false, proved = true;
        for (size_t i = 0; i < program->told_of.length; i++) {
            const Told *told = program->told_of.at[i];
            if (!same_line(told->proof, proof)) continue;
            if (!told->use) result = true, proved &= told->proved;
            else if (told->use->source == program->top) add_line(&uses, told->use);
        }
        if (result) add(&out, "    %s\n", proved ? "proved" : "checked while running");
        if (uses.length) qsort(uses.at, uses.length, sizeof *uses.at, by_line);
        for (size_t u = 0; u < uses.length; u++) {
            proved = true;
            for (size_t i = 0; i < program->told_of.length; i++) {
                const Told *told = program->told_of.at[i];
                if (same_line(told->proof, proof) && same_line(told->use, uses.at[u])) proved &= told->proved;
            }
            add(&out, "    line %d: %s\n", ((const Line *)uses.at[u])->number, proved ? "proved" : "checked while running");
        }
        if (!result && !uses.length) add(&out, "    not used\n");
    }
    return out.at;
}
