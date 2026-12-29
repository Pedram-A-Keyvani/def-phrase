/* A def proves the lines under its `Proofs:` once, for every value, before anything runs, and with proven phrases alone.
 * What it cannot show by itself it asks of whoever uses it, as a need. So a proof is a chain: each phrase in it has
 * its own proof, down to the words in C, whose lines are taken as they are. This file goes through the lines of each def,
 * and of the program, as they would run, and asks at each what follows from what is known there (follows.c). */
#include "inside.h"
#include <stdlib.h>
#include <string.h>

/* the word of a question for each of LINES, its places the def's own. Under `Proofs:` a line may speak of more: a new name
 * in capitals is any value, and a name of the body is what the body sets it to */
static void one_more_place(Word *asked, const char *name, int of_body) {
    for (int n = 0; n < asked->takes; n++) if (!strcmp(asked->names[n], name)) return;
    if (asked->takes > 6) return;
    asked->body_name[asked->takes] = of_body, asked->names[asked->takes++] = name;
    if (of_body) asked->of_body = true;
    else asked->any_value = true;
}
static const List *asked_of(Word *word, const List *lines, List *all) {
    for (size_t i = all->length; i < lines->length; i++) {
        Line *said = lines->at[i], *line = take(sizeof *line);
        *line = *word->line, line->below = (List){0};
        push(&line->below, said);
        Word *asked = take(sizeof *asked);
        *asked = *word;
        asked->line = line, asked->promise_of = word, asked->number = -1, asked->body = NULL, asked->thinness = 0;
        asked->proofs = asked->promises = asked->needs = asked->needed = asked->changed = (List){0};
        asked->proving = NULL;
        if (word->does == CCODE) asked->does = TREE, asked->reads = BODY_WORDS, asked->answers = ASKS_NOTHING, asked->as_c = NULL;
        Tokens tokens = tokens_of(said, said->text);
        for (int t = 0; lines == &word->proofs && t < tokens.length; t++) {
            const char *text = tokens.at[t].text;
            if (tokens.at[t].kind != WORD) continue;
            if (text[strspn(text, "ABCDEFGHIJKLMNOPQRSTUVWXYZ")] == 0) { if (text[1]) one_more_place(asked, text, 0); continue; }
            for (size_t n = word->takes; word->does == TREE && word->body && n < word->body->scope.names.length; n++)
                if (!strcmp(word->body->scope.names.at[n], text) && !global_of(&word->body->scope, n)) one_more_place(asked, text, n + 1);
        }
        push(all, asked);
    }
    return all;
}
const List *promises(Word *word) { return asked_of(word, &word->proofs, &word->promises); }
const List *needs_asked(Word *word) { return asked_of(word, &word->needs, &word->needed); }
static const Line *text_of(const Word *asked) { return asked->line->below.at[0]; }

/* ---- the ways through lines. A name stands for the value it was last given: a value as it was then, which nothing changes */
enum { WAYS = 16, WAYS_OF_PROGRAM = 4 };
typedef struct { List facts; const Node **names; const Node *gives; bool unclear; /* it gives something, but what is not known */ } Way;
typedef struct { const Scope *scope; Kinds *kinds; const Line *line; bool asks; /* what is needed is asked: this time around is the last */ } Place;
static Place here;
static struct { const Types *types; Program *program; Word *word; Proving *of; Word *waits; int fresh; } now;
Proving *now_proving(void) { return now.of; }

typedef struct { const Line *line; const char *said; } Unshown; /* a need of what a line uses */
static const Node *some_value(const char *name) {
    Node *made = take(sizeof *made);
    *made = (Node){.what = VARIABLE, .variable = 100 + now.fresh++, .text = name};
    return made;
}
static bool shown_here(Known goal, const List *facts) { return shown(now.program, now.word, goal, facts); }
static Way *another(const Way *way) {
    Way *made = take(sizeof *made);
    size_t size = here.scope->names.length * sizeof *way->names;
    *made = *way, made->facts = (List){0}, made->names = take(size + 1);
    if (size) memcpy(made->names, way->names, size);
    for (size_t f = 0; f < way->facts.length; f++) push(&made->facts, way->facts.at[f]);
    return made;
}
static void forget(Way *way, int n) { way->names[n] = some_value(here.scope->names.at[n]); }
static const Node *now_is(const Node *node, Way *way) { /* NODE with what its names stand for */
    if (node->what == VARIABLE) {
        const Global *global = global_of(here.scope, node->variable);
        if (global && !global->fixed) return some_value(node->text); /* shared: any word may set it */
        if (!way->names[node->variable]) forget(way, node->variable);
        return way->names[node->variable];
    }
    if (node->what == BLOCK || !node->length) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)now_is(node->at[i], way);
    return made;
}
static void knows(Way *way, const Node *question, bool truth) { know(&way->facts, plain_known(question, truth)); }
static void forget_set(Way *way, const Node *node);
static void forget_lines(Way *way, const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        forget_set(way, s->node), forget_lines(way, &s->block);
    }
}
static void forget_set(Way *way, const Node *node) { /* every name NODE sets or changes */
    if (!node) return;
    for (int p = 0; node->what == CALL && p < node->length; p++)
        if ((node->naming == p + 1 || changed_places(node->word) & 1u << p) && node->at[p]->what == VARIABLE) forget(way, node->at[p]->variable);
    for (int i = 0; i < node->length; i++) forget_set(way, node->at[i]);
    forget_lines(way, &node->block);
}
static void may_change(Way *way, const Node *node) {
    if (changes_nothing(node)) return;
    for (size_t n = 0; n < here.scope->names.length; n++)
        if (!here.kinds[n] || here.kinds[n] & ~(NOTHING | BOOL | INT | FLOAT | TEXT)) forget(way, n);
}

/* ---- what each phrase of a line needs is shown where it is used */
static void spell(Text *out, const Node *node) {
    if (node->what == STRING_VALUE) { add(out, "\"%s\"", node->text); return; }
    if (node->what != CALL) { add(out, "%s", node->text ? node->text : node->what == LIST_VALUE ? "[...]" : "..."); return; }
    const Tokens *pattern = node->word->patterns.at[0];
    for (int i = 0, n; i < pattern->length; i++) {
        if (i) add(out, " ");
        if (!is_slot(pattern->at[i].text, &n)) { add(out, "%s", pattern->at[i].text); continue; }
        bool inside = node->at[n]->what == CALL && node->at[n]->length;
        if (inside) add(out, "(");
        spell(out, node->at[n]);
        if (inside) add(out, ")");
    }
}
static const char *spelled(const Node *node) { Text t = {0}; spell(&t, node); return t.at; }
static const char *spelled_goal(Known goal) { /* `A is not more than B`, or `not (...)` */
    const char *said = spelled(goal.node), *is = strstr(said, " is ");
    if (goal.truth) return said;
    return is && !strchr(said, '(') ? form("%.*s is not %s", (int)(is - said), said, is + 4) : form("not (%s)", said);
}
static void show_needs(const Node *node, Way *way) {
    Word *word = node->word;
    if (!word->needs.length) return;
    const Node *call = now_is(node, way);
    const Node *const *given = (const Node *const *)call->at;
    for (size_t i = 0; i < needs_asked(word)->length; i++) {
        const Node *when, *said = said_by_line(now.program, word->needed.at[i], &when);
        if (!said) continue;
        List facts = another(way)->facts;
        if (when) know(&facts, plain_known(filled_in(when, given, word->takes), true));
        Known goal = plain_known(filled_in(said, given, word->takes), true);
        if (shown_here(goal, &facts)) { ((Node *)node)->shown |= 1u << i; continue; }
        ((Node *)node)->unshown |= 1u << i;
        Unshown *one = take(sizeof *one);
        *one = (Unshown){here.line, form("`%s` needs `%s`, and nothing before it shows that", spelled(call), spelled_goal(goal))};
        bool told = false;
        for (size_t u = 0; u < now.of->unshown.length; u++) {
            const Unshown *other = now.of->unshown.at[u];
            told |= other->line == one->line && !strcmp(other->said, one->said);
        }
        if (!told) push(&now.of->unshown, one);
    }
}
static void needs_of(const Node *node, Way *way) {
    if (node->what == BLOCK || !here.asks) return;
    if (node->what != CALL) { for (int i = 0; i < node->length; i++) needs_of(node->at[i], way); return; }
    unsigned later = later_places(node->word);
    int decides = decides_place(node->word), nth = 0;
    for (int p = 0; p < node->length; p++) if (!(later & 1u << p)) needs_of(node->at[p], way);
    if (node->naming && later) forget_set(way, node);
    for (int p = 0; p < node->length; p++) {
        if (!(later & 1u << p) || node->at[p]->what == BLOCK) continue;
        Way *there = another(way);
        if (decides >= 0 && nth < 2) knows(there, now_is(node->at[decides], way), nth == 0);
        nth++;
        needs_of(node->at[p], there);
    }
    show_needs(node, way);
}

/* ---- loops. What may stay true each time around: the lines under `Proofs:` about a name of the body, and those about what
 * the def gives, said of a name instead. A name of the body is VARIABLE LATER + its number, until its value is known */
enum { LATER = 1 << 20 };
typedef struct { const Node *node, *when; Word *line; /* the one that says it of a name, or NULL */ bool out; } Stays;
static void run_lines(const List *lines, List *ways, List *ended);
static bool at_the_end(const Node *when) { return when && when->what == CALL && when->word->is_end; }
static bool speaks_of(const Node *node, int place) {
    if (node->what == VARIABLE) return node->variable == place;
    for (int i = 0; i < node->length; i++) if (speaks_of(node->at[i], place)) return true;
    return false;
}
static const Node *said_now(const Node *node, Way *way) {
    if (node->what == VARIABLE && node->variable >= LATER) {
        int n = node->variable - LATER;
        if (!way->names[n]) forget(way, n);
        return way->names[n];
    }
    if (node->what != CALL || !node->length) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)said_now(node->at[i], way);
    return made;
}
static bool speaks_of_set(const Node *node, const Way *before, const Way *after) {
    if (node->what == VARIABLE) return node->variable >= LATER && before->names[node->variable - LATER] != after->names[node->variable - LATER];
    for (int i = 0; i < node->length; i++) if (speaks_of_set(node->at[i], before, after)) return true;
    return false;
}
static const Node *of_name(int n) {
    Node *made = take(sizeof *made);
    *made = (Node){.what = VARIABLE, .variable = LATER + n, .text = here.scope->names.at[n]};
    return made;
}
/* what LINE says, of the body's names; of the name RESULT when it is about what the def gives */
static bool stays_of(Word *line, int result, Stays *made) {
    const Node *when, *said = said_by_line(now.program, line, &when), *places[9] = {0};
    if (!said) return false;
    for (int p = 0; p < line->takes; p++) if (line->body_name[p]) places[p] = of_name(line->body_name[p] - 1);
    if (line->about_result) places[line->takes - 1] = of_name(result);
    *made = (Stays){filled_in(said, places, line->takes), when ? filled_in(when, places, line->takes) : NULL, line->about_result ? NULL : line, false};
    return true;
}
static bool still_so(const Stays *stays, Way *way) {
    List facts = another(way)->facts;
    if (stays->when) know(&facts, plain_known(said_now(stays->when, way), true));
    return shown_here(plain_known(said_now(stays->node, way), true), &facts);
}
static List may_stay(const Way *before, const Way *after) {
    List all = {0};
    for (size_t i = 0; now.word && i < promises(now.word)->length; i++) {
        Word *line = now.word->promises.at[i];
        promise_read(now.program, line);
        if (!line->of_body && !line->about_result) continue;
        for (int n = line->about_result ? now.word->takes : 0; n < (line->about_result ? (int)here.scope->names.length : 1); n++) {
            Stays one;
            if (!stays_of(line, n, &one) || !speaks_of_set(one.node, before, after)) continue;
            Stays *kept = take(sizeof *kept);
            *kept = one, push(&all, kept);
        }
    }
    return all;
}
static void take_as_so(Way *way, const List *stays) {
    for (size_t i = 0; i < stays->length; i++) {
        const Stays *one = stays->at[i];
        Known so = plain_known(said_now(one->node, way), true);
        if (one->when) so.when = said_now(one->when, way);
        know(&way->facts, so);
    }
}
/* what the word of NODE says holds once it ended, `QUESTION when it ends`, of what the names are then */
static void after(const Node *node, Way *way) {
    Word *word = node->word;
    if (!word->proofs.length) return;
    for (size_t i = 0; i < promises(word)->length; i++) {
        const Node *when, *said = said_by_line(now.program, word->promises.at[i], &when);
        if (!said || !at_the_end(when) || ((Word *)word->promises.at[i])->why_not || !usable(word)) continue;
        const Node *places[9] = {0};
        bool plain = true; /* a question that changes something may be answered another way right after */
        for (int p = 0; p < node->length; p++) {
            if (node->at[p]->what == BLOCK) continue;
            if (speaks_of(said, p)) plain &= changes_nothing(node->at[p]);
            places[p] = now_is(node->at[p], way);
        }
        if (plain) knows(way, filled_in(said, places, 9), true);
    }
}
/* the lines under a word, the block at place P of NODE, from what is known of any time around */
static List once_around(const Node *node, int p, int nth, const Node *question, Way *before, const Way *any, const List *stays, List *ended) {
    Word *word = node->word;
    Way *way = another(any);
    forget_set(way, node), may_change(way, node);
    take_as_so(way, stays);
    if (question && nth < 2) knows(way, question, nth == 0);
    for (size_t i = 0; i < promises(word)->length; i++) { /* what the word says holds in its lines */
        const Node *when, *said = said_by_line(now.program, word->promises.at[i], &when), *places[9] = {0};
        if (!said || when) continue;
        for (int a = 0; a < node->length; a++)
            if (node->at[a]->what != BLOCK) places[a] = now_is(node->at[a], a == node->naming - 1 || later_places(word) & 1u << a ? way : before);
        knows(way, filled_in(said, places, 9), true);
    }
    List ways = {0};
    push(&ways, way), run_lines(&node->at[p]->block, &ways, ended);
    return ways;
}
static void around(const Node *node, Way *way, List *next, List *ended) {
    const int decides = decides_place(node->word);
    const Place place = here;
    const Node *question = decides >= 0 ? now_is(node->at[decides], way) : NULL;
    Way *before = another(way);
    forget_set(way, node), may_change(way, node);
    List all = may_stay(before, way), stays = {0};
    for (size_t i = 0; i < all.length; i++) {
        Stays *one = all.at[i];
        if (still_so(one, before)) push(&stays, one);
        else if (one->line && here.asks) one->line->why_not = form("it does not hold before the loop at line %d", place.line->number);
    }
    for (bool last = false;;) { /* take them all to be so, go around once, and leave out what is not so then, until all are */
        List kept = {0}, not_now = {0};
        here.asks = place.asks && last;
        for (int p = 0, nth = 0; p < node->length; p++) {
            if (node->at[p]->what != BLOCK) continue;
            List ways = once_around(node, p, nth++, question, before, way, &stays, last ? ended : &not_now);
            here.line = place.line;
            for (size_t i = 0; i < stays.length && !last; i++)
                for (size_t w = 0; w < ways.length; w++) if (!((Stays *)stays.at[i])->out) ((Stays *)stays.at[i])->out = !still_so(stays.at[i], ways.at[w]);
        }
        if (last) break;
        for (size_t i = 0; i < stays.length; i++) {
            Stays *one = stays.at[i];
            if (!one->out) push(&kept, one);
            else if (one->line && place.asks) one->line->why_not = form("it holds before the loop at line %d, but nothing shows that it still does after going around it", place.line->number);
        }
        last = kept.length == stays.length, stays = kept;
    }
    here = place;
    take_as_so(way, &stays), after(node, way);
    way->unclear = true, push(next, way);
}

/* ---- the lines, one after another */
static bool has_list(const Node *node) { /* a list is itself, not what is in it: the name stands for it */
    if (node->what == LIST_VALUE) return true;
    for (int i = 0; i < node->length; i++) if (has_list(node->at[i])) return true;
    return false;
}
static bool gives_nothing(const Word *word) {
    for (size_t v = 0; v < word->versions.length; v++) if (((const Version *)word->versions.at[v])->gives || ((const Version *)word->versions.at[v])->gives_places) return false;
    return word->does == CCODE && word->versions.length;
}
static const Node *once(const Node *node, Way *way);
/* what NODE sets a name of the body to, when that is plain: `name is VALUE`, or a word of that one line, `divisor goes up by 1` */
static const Node *sets_to(const Node *node, Way *way, int *name) {
    const Word *word = node->word;
    const Node *line = node, *value = NULL;
    if (!node->naming) {
        const Statement *s = word->does == TREE && word->body && word->body->lines.length == 1 && word->body->scope.names.length == (size_t)word->takes ? word->body->lines.at[0] : NULL;
        if (!s || s->question || s->block.length || !s->node || s->node->what != CALL || !s->node->naming) return NULL;
        line = s->node;
    }
    if (!line->word->sets_name || line->word->set_from < 0) return NULL;
    const Node *named = line->at[line->naming - 1];
    value = line->at[line->word->set_from];
    if (line != node && named->what == VARIABLE) named = node->at[named->variable];
    if (named->what != VARIABLE || (line != node && (has_list(value) || !gives_the_same(value)))) return NULL;
    *name = named->variable;
    if (value->what == LIST_VALUE) { Node *list = (Node *)some_value(here.scope->names.at[*name]); return list->made_by = value, list; } /* a list is itself, not what is in it */
    if (has_list(value)) return NULL;
    if (line == node) return once(value, way);
    const Node *given[9] = {0};
    for (int p = 0; p < node->length; p++) {
        if (node->at[p]->what == BLOCK || has_list(node->at[p]) || !gives_the_same(node->at[p]) || !changes_nothing(node->at[p])) return NULL;
        given[p] = now_is(node->at[p], way);
    }
    return changes_nothing(value) ? filled_in(value, given, word->takes) : NULL;
}
static const Node *for_itself(const Node *node, const Word *word, const Node *result);
/* What NODE gives, as it is now. Another call may give another value, so it is a value of its own: what the word's lines say of what it
 * gives is known of it */
static const Node *once(const Node *node, Way *way) {
    if (node->what != CALL || gives_the_same(node)) return now_is(node, way);
    Node *made = take(sizeof *made), *value = (Node *)some_value("a value");
    *made = *node, made->at = take(node->length * sizeof *made->at + 1);
    bool later = later_places(node->word), blocks = block_places(node->word);
    if (later || blocks) return value;
    for (int p = 0; p < node->length; p++) made->at[p] = (Node *)once(node->at[p], way);
    if (gives_the_same(made)) return made;
    value->made_by = made;
    if (!node->word->proofs.length || !usable(node->word)) return value;
    for (size_t i = 0; i < promises(node->word)->length; i++) {
        Word *line = node->word->promises.at[i];
        const Node *when, *said = said_by_line(now.program, line, &when), *places[9] = {0};
        if (!said || line->of_body || line->any_value || line->why_not || at_the_end(when) || (node->word == now.word && !line->about_result)) continue;
        for (int p = 0; p < node->length; p++) places[p] = made->at[p];
        Known so = plain_known(filled_in(for_itself(with_result(line, said, value), node->word, value), places, node->length), true);
        if (when) so.when = filled_in(for_itself(with_result(line, when, value), node->word, value), places, node->length);
        know(&way->facts, so);
    }
    return value;
}
static void run_one(const Node *node, Way *way, List *next, List *ended) {
    if (node->what != CALL) { needs_of(node, way), way->gives = now_is(node, way), way->unclear = false, push(next, way); return; }
    const Word *word = node->word;
    int rule = rule_place(word), decides = decides_place(word);
    bool blocks = false;
    for (int p = 0; p < node->length; p++) blocks |= node->at[p]->what == BLOCK;
    if (word->stops) needs_of(node, way); /* nothing comes after it */
    else if (blocks) {
        Way *each_time = another(way); /* where a question is asked again */
        forget_set(each_time, node), may_change(each_time, node);
        for (int p = 0; p < node->length; p++) if (node->naming != p + 1) needs_of(node->at[p], later_places(word) & 1u << p ? each_time : way);
        around(node, way, next, ended);
    } else if (rule >= 0) { /* `RULE when QUESTION` */
        needs_of(node->at[decides], way);
        const Node *question = now_is(node->at[decides], way);
        may_change(way, node->at[decides]);
        Way *yes = another(way);
        knows(yes, question, true), knows(way, question, false);
        run_one(node->at[rule], yes, word->ends ? ended : next, ended);
        push(next, way);
    } else if (word->ends) {
        if (word->takes == 1) { run_one(node->at[0], way, ended, ended); return; }
        way->gives = NULL, way->unclear = word->takes > 0, push(ended, way);
    } else {
        needs_of(node, way);
        int name;
        const Node *is = sets_to(node, way, &name);
        if (!node->naming && !gives_nothing(word)) way->gives = once(node, way), way->unclear = false; /* else the def keeps what it has */
        forget_set(way, node), may_change(way, node);
        if (is) way->names[name] = is;
        after(node, way);
        push(next, way);
    }
}
/* what is so in every one of WAYS */
static Way *as_one(const List *ways) {
    Way *one = another(ways->at[0]);
    one->facts = (List){0}, one->unclear = true;
    for (size_t f = 0; f < ((Way *)ways->at[0])->facts.length; f++) {
        const Known *fact = ((Way *)ways->at[0])->facts.at[f];
        bool all = true;
        for (size_t w = 1; w < ways->length && all; w++) {
            const List *facts = &((Way *)ways->at[w])->facts;
            all = false;
            for (size_t k = 0; k < facts->length && !all; k++) all = facts->at[k] == fact;
        }
        if (all) push(&one->facts, (void *)fact);
    }
    for (size_t n = 0; n < here.scope->names.length; n++)
        for (size_t w = 1; w < ways->length; w++) if (((Way *)ways->at[w])->names[n] != one->names[n]) { forget(one, n); break; }
    return one;
}
static void run_lines(const List *lines, List *ways, List *ended) {
    for (size_t i = 0; i < lines->length; i++) {
        const Statement *s = lines->at[i];
        List next = {0};
        for (size_t w = 0; w < ways->length; w++) {
            Way *way = ways->at[w];
            here.line = s->line;
            if (!s->node) { way->unclear = true, push(&next, way); continue; }
            if (!s->question) { run_one(s->node, way, &next, ended); continue; }
            needs_of(s->node, way);
            const Node *question = line_before(s) ? NULL : now_is(s->node, way);
            way->unclear |= !question; /* what the line before it gives */
            forget_set(way, s->node), may_change(way, s->node);
            Way *yes = another(way);
            if (question) knows(yes, question, true), knows(way, question, false);
            List inside = {0};
            push(&inside, yes), run_lines(&s->block, &inside, ended);
            for (size_t y = 0; y < inside.length; y++) push(&next, inside.at[y]);
            push(&next, way);
        }
        if (next.length > (now.word ? WAYS : WAYS_OF_PROGRAM)) { /* too many to follow one by one */
            Way *one = as_one(&next);
            next = (List){0}, push(&next, one);
        }
        *ways = next;
    }
}
/* the ways through the body of WORD, or of the program, when what it needs holds */
static List ways_through(Word *word, const Body *body) {
    Way *start = take(sizeof *start);
    List ways = {0}, ended = {0};
    size_t names = body->scope.names.length;
    here = (Place){&body->scope, take((names + 1) * sizeof(Kinds)), word ? word->line : NULL, true};
    for (size_t i = 0; i < now.types->instances.length; i++) {
        const Instance *one = now.types->instances.at[i];
        for (size_t n = 0; one->body == body && n < names; n++) here.kinds[n] |= one->variables[n];
    }
    start->names = take((names + 1) * sizeof *start->names);
    for (int n = 0; word && n < word->takes; n++) start->names[n] = call_of(word)->at[n];
    for (size_t i = 0; word && i < needs_asked(word)->length; i++) {
        const Node *when, *said = said_by_line(now.program, word->needed.at[i], &when);
        if (!said) continue;
        Known so = plain_known(said, true);
        so.when = when, know(&start->facts, so);
    }
    push(&ways, start), run_lines(&body->lines, &ways, &ended);
    for (size_t i = 0; i < ways.length; i++) push(&ended, ways.at[i]);
    return ended;
}

/* ---- the lines under `Proofs:` */
static bool prove(Word *word);
/* a phrase may be used in a proof once it is proven; one that is being proven now is not yet */
bool usable(Word *word) {
    if (word == now.word) return true;
    if (word->proving && word->proving->state == BEING_PROVEN) return now.waits = word, false;
    return prove(word);
}
/* the first phrase of NODE that is a def not proven, or NULL */
static Word *unproven_in(const Node *node) {
    if (!node || node->what != CALL) return NULL;
    if (node->word->does == TREE && !usable(node->word)) return node->word;
    for (int i = 0; i < node->length; i++) { Word *found = unproven_in(node->at[i]); if (found) return found; }
    return NULL;
}
/* NODE with RESULT in place of the word's own phrase, `A is odd` in a line under `def A is odd` */
static bool says_itself(const Node *node, const Word *word) {
    bool itself = node->what == CALL && node->word == word;
    for (int p = 0; itself && p < node->length; p++) itself = node->at[p]->what == VARIABLE && node->at[p]->variable == p;
    return itself;
}
static bool says_of_itself(const Node *node, const Word *word) {
    if (says_itself(node, word)) return true;
    for (int i = 0; i < node->length; i++) if (says_of_itself(node->at[i], word)) return true;
    return false;
}
static const Node *for_itself(const Node *node, const Word *word, const Node *result) {
    if (!node || says_itself(node, word)) return node ? result : NULL;
    if (!node->length) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)for_itself(node->at[i], word, result);
    return made;
}
/* why LINE does not hold of what each of WAYS gives, or NULL */
static const char *not_in_every_way(const Word *line, const Node *said, const Node *when, const List *ways) {
    for (size_t w = 0; w < ways->length; w++) {
        const Way *way = ways->at[w];
        const Node *gives = way->unclear || !way->gives ? some_value("the result") : way->gives;
        List facts = another(way)->facts;
        if (when) know(&facts, plain_known(for_itself(with_result(line, when, gives), now.word, gives), true));
        Known goal = plain_known(for_itself(with_result(line, said, gives), now.word, gives), true);
        if (shown_here(goal, &facts)) continue; /* a way that no value takes, too */
        if (way->unclear) return "what the def gives cannot be followed: say it in a line of its own at the end";
        return way->gives ? form("it can give `%s`, and nothing proven shows `%s`", spelled(way->gives), spelled_goal(goal)) : "the def can end and give nothing";
    }
    return NULL;
}
static const char *not_proven(Word *word, Word *line, const List *ways) {
    const Node *when, *said = said_by_line(now.program, line, &when);
    if (!said) return "it is not one question";
    Word *open = unproven_in(said);
    if (!open) open = unproven_in(when);
    if (open) return form("it uses `%s`, which is not proven%s", phrase_text(open, 0), !open->proving || open->proving->state != BEING_PROVEN ? "" : ": the two would only prove each other");
    if (line->about_result || (!one_line(word) && says_of_itself(said, word) && steady(word))) return line->of_body ? "it speaks both of what the def gives and of a name in it" : not_in_every_way(line, said, when, ways);
    if (line->of_body) {
        Stays stays;
        stays_of(line, 0, &stays);
        for (size_t w = 0; w < ways->length; w++) {
            Way *way = another(ways->at[w]);
            bool set = true;
            for (int p = 0; p < line->takes; p++) set &= !line->body_name[p] || way->names[line->body_name[p] - 1];
            if (set && !still_so(&stays, way)) return "nothing proven shows it where the def ends";
        }
        return NULL;
    }
    if (at_the_end(when)) { /* of what its places are then */
        for (size_t w = 0; w < ways->length; w++) {
            const Way *way = ways->at[w];
            Known goal = plain_known(filled_in(said, way->names, word->takes), true);
            if (!shown_here(goal, &way->facts)) return form("nothing proven shows `%s` where the def ends", spelled_goal(goal));
        }
        return NULL;
    }
    List facts = {0};
    for (size_t n = 0; n < needs_asked(word)->length; n++) {
        const Node *on, *need = said_by_line(now.program, word->needed.at[n], &on);
        if (!need) continue;
        Known so = plain_known(need, true);
        so.when = on, know(&facts, so);
    }
    if (when) know(&facts, plain_known(when, true));
    return shown_here(plain_known(said, true), &facts) ? NULL : form("nothing proven shows it; what whoever uses the def has to show goes over the body, further in than it");
}
static bool ends_of(Word *line) { const Node *when; return said_by_line(now.program, line, &when) && at_the_end(when); }
static bool prove(Word *word) {
    if (!word->proving) word->proving = take(sizeof *word->proving);
    Proving *of = word->proving;
    if (of->state == PROVEN || of->state == NOT_PROVEN) return of->state == PROVEN;
    if (word->does == CCODE) return of->state = word->proofs.length ? PROVEN : NOT_PROVEN, of->state == PROVEN;
    if (of->waits && of->waits->proving->state == BEING_PROVEN) return now.waits = of->waits, false;
    const Place place = here; /* a phrase may be proven in the middle of another */
    Word *const before = now.word, *const waited = now.waits;
    Proving *const outer = now.of;
    *of = (Proving){.state = BEING_PROVEN};
    now.word = word, now.of = of, now.waits = NULL;
    if (!word->body) promise_read(now.program, word);
    bool again = true, all = word->proofs.length > 0;
    for (size_t i = 0; i < promises(word)->length; i++) {
        const Node *when, *said = said_by_line(now.program, word->promises.at[i], &when);
        of->of_itself |= (said && calls(said, word)) || (when && calls(when, word));
    }
    while (again) { /* a call of itself is taken to give what the lines say; when one is not proven, all are seen again without it */
        again = false, of->uses = of->unshown = (List){0};
        for (size_t i = 0; i < word->promises.length; i++) ((Word *)word->promises.at[i])->proven = false;
        List ways = ways_through(word, word->body);
        for (size_t i = 0; i < word->promises.length; i++) {
            Word *line = word->promises.at[i];
            if (!line->why_not) line->why_not = not_proven(word, line, &ways), again |= line->why_not && (line->about_result || ends_of(line));
            line->proven = !line->why_not, all &= line->proven;
        }
    }
    here = place, now.word = before, now.of = outer;
    bool waits = !all && now.waits && now.waits != word && now.waits->proving->state == BEING_PROVEN;
    of->state = waits ? NOT_SEEN : all && !of->unshown.length ? PROVEN : NOT_PROVEN, of->waits = waits ? now.waits : NULL;
    for (size_t i = 0; waits && i < word->promises.length; i++) ((Word *)word->promises.at[i])->why_not = NULL;
    if (!waits) now.waits = waited;
    return of->state == PROVEN;
}

/* ---- the whole program */
static bool in_app(const Program *program, const Word *word) {
    return program->top && word->line->source && package_of(word->line->source->path) == package_of(program->top->path);
}
static Proving *of_program(Program *program) {
    if (!program->proving) program->proving = take(sizeof *program->proving);
    return program->proving;
}
/* the lines of WORD, whose C is not read, are taken as true: one that cannot be, by what the words in it answer and prove, is refused */
static void refuse_impossible(Word *word) {
    for (size_t i = 0; i < promises(word)->length; i++) {
        Word *line = word->promises.at[i];
        const Node *when, *said = said_by_line(now.program, line, &when);
        List facts = {0};
        if (!said || at_the_end(when)) continue;
        if (when) know(&facts, plain_known(when, true));
        Known never = plain_known(said, false);
        if (shown_here(never, &facts)) fail(text_of(line), "this cannot be so: what the words in it answer, and what is proven of them, say the opposite");
    }
}
/* every def of the app, and those of the libraries it uses, whose needs are asked while running when they are not shown */
void prove_all(const Types *types) {
    Program *program = types->program;
    now.types = types, now.program = program;
    for (size_t w = 0; w < program->words.length; w++) {
        Word *word = program->words.at[w];
        if (word->does == TREE && word->body && in_app(program, word)) prove(word);
    }
    for (size_t i = 1; i < types->instances.length; i++) {
        Word *word = ((const Instance *)types->instances.at[i])->word;
        if (!word->promise_of) prove(word);
    }
    now.word = NULL, now.of = of_program(program);
    for (size_t w = 0; w < program->words.length; w++) {
        Word *word = program->words.at[w];
        if (word->does == CCODE && !word->line->words_of && in_app(program, word)) refuse_impossible(word);
    }
    ways_through(NULL, ((const Instance *)types->instances.at[0])->body);
}
static const Source *shown_first; /* the file that was asked for */
static int in_files(const void *a, const void *b) {
    const Line *one = (*(const Word *const *)a)->line, *other = (*(const Word *const *)b)->line;
    if (one->source == other->source) return one->number - other->number;
    return one->source == shown_first ? -1 : other->source == shown_first ? 1 : strcmp(one->file, other->file);
}
static size_t say_unshown(Text *out, const List *unshown) {
    for (size_t u = 0; u < unshown->length; u++) {
        const Unshown *one = unshown->at[u];
        add(out, "    line %d: %s\n", one->line->number, one->said);
    }
    return unshown->length;
}
/* `def-phrase proofs`: each def of the app with each line it proves, and what is not shown; the lines of a word in C, which are taken as true. LEFT: how many are not proven */
char *report_proofs(Program *program, size_t *left) {
    Text out = {0};
    List words = {0};
    size_t said_to_hold = 0, taken = 0; /* the lines under `Proofs:`, and those of words in C */
    *left = 0;
    for (size_t w = 0; w < program->words.length; w++) {
        Word *word = program->words.at[w];
        if (word->line->words_of && word->proving && word->proving->state == PROVEN) continue; /* a line made it, `a size has width`: nobody wrote its proof */
        if (word->does == TREE && in_app(program, word)) said_to_hold += word->promises.length;
        if (word->does == TREE && word->proving && in_app(program, word) && (word->proofs.length || word->proving->unshown.length)) push(&words, word);
        if (word->does == CCODE && !word->line->words_of && in_app(program, word) && (word->answered || promises(word)->length)) push(&words, word);
    }
    shown_first = program->top;
    if (words.length) qsort(words.at, words.length, sizeof *words.at, in_files);
    for (size_t w = 0; w < words.length; w++) {
        Word *word = words.at[w];
        if (word->line->source != program->top) add(&out, "%s, ", word->line->file);
        add(&out, "line %d: %s\n", word->line->number, phrase_text(word, 0));
        if (word->does == CCODE) { /* its C is not read */
            if (word->answered) add(&out, "    line %d: `%s` is taken as true\n", word->answered->number, word->answered->text), taken++;
            for (size_t i = 0; i < word->promises.length; i++, taken++) add(&out, "    line %d: `%s` is taken as true\n", text_of(word->promises.at[i])->number, text_of(word->promises.at[i])->text);
            continue;
        }
        for (size_t i = 0; i < word->promises.length; i++) {
            const Word *line = word->promises.at[i];
            add(&out, "    line %d: `%s` %s%s\n", text_of(line)->number, text_of(line)->text, line->proven ? "is proven" : "is not proven: ", line->proven ? "" : line->why_not);
            *left += !line->proven;
        }
        *left += say_unshown(&out, &word->proving->unshown);
        const List *uses = &word->proving->uses;
        size_t said = 0;
        for (size_t u = 0; u < uses->length; u++) if (((const Word *)uses->at[u])->does == TREE) add(&out, "%s`%s`", said++ ? ", " : "    with ", phrase_text(uses->at[u], 0));
        if (said) add(&out, "\n");
    }
    const List *unshown = &of_program(program)->unshown;
    if (unshown->length) add(&out, "the program's lines\n"), *left += say_unshown(&out, unshown);
    if (taken) add(&out, "taken as true: %zu, of words in C, which the compiler does not read\n", taken);
    if (*left) add(&out, "not proven: %zu\n", *left);
    else add(&out, said_to_hold || taken ? "all proven\n" : "all proven: what is needed is shown, but no def here says what it proves, under `Proofs:`\n");
    return out.at;
}
