/* Going through lines, one after another, as they would run: a question makes two ways of one, where it holds and where it does not. */
#include "through.h"

enum { WAYS = 16, WAYS_OF_PROGRAM = 4 }; /* more are made one */

static void run_one(const Node *node, Way *way, List *next, List *ended);

/* ---- one line */
static void give_value(const Node *node, Way *way, List *next) {
    needs_of(node, way);
    way->gives = now_is(node, way), way->unclear = false;
    push(next, way);
}
static bool has_block(const Node *node) {
    for (int p = 0; p < node->length; p++) if (node->at[p]->what == BLOCK) return true;
    return false;
}
static void run_around(const Node *node, Way *way, List *next, List *ended) {
    unsigned later = later_places(node->word);
    Way *each_time = another(way); /* where a question is asked again */
    forget_set(each_time, node), may_change(each_time, node);
    for (int p = 0; p < node->length; p++) if (p != node->naming - 1) needs_of(node->at[p], has_bit(later, p) ? each_time : way);
    go_around(node, way, next, ended);
}
static void run_rule(const Node *node, Way *way, List *next, List *ended) { /* `RULE when QUESTION` */
    const Node *asked = node->at[decides_place(node->word)], *rule = node->at[rule_place(node->word)];
    needs_of(asked, way);
    const Node *question = now_is(asked, way);
    may_change(way, asked);
    Way *yes = another(way);
    know(&yes->facts, it_is(question)), know(&way->facts, it_is_not(question));
    run_one(rule, yes, node->word->ends ? ended : next, ended);
    push(next, way);
}
static void run_end(const Node *node, Way *way, List *ended) {
    if (node->word->takes == 1) { run_one(node->at[0], way, ended, ended); return; } /* with what it gives */
    way->gives = NULL, way->unclear = node->word->takes > 0;
    push(ended, way);
}
static bool gives_nothing(const Word *word) {
    each(const Version, version, &word->versions) if (version->gives || version->gives_places) return false;
    return word->does == CCODE && word->versions.length;
}
static void run_step(const Node *node, Way *way, List *next) {
    needs_of(node, way);
    int name;
    const Node *set = sets_to(node, way, &name);
    bool keeps_what_it_has = node->naming || gives_nothing(node->word);
    if (!keeps_what_it_has) way->gives = given_once(node, way), way->unclear = false;
    forget_set(way, node), may_change(way, node);
    if (set) way->names[name] = set;
    know_ended(node, way);
    push(next, way);
}
static void run_one(const Node *node, Way *way, List *next, List *ended) {
    if (!is_call(node)) give_value(node, way, next);
    else if (node->word->stops) needs_of(node, way); /* nothing comes after it */
    else if (has_block(node)) run_around(node, way, next, ended);
    else if (rule_place(node->word) >= 0) run_rule(node, way, next, ended);
    else if (node->word->ends) run_end(node, way, ended);
    else run_step(node, way, next);
}

/* ---- a question, and the lines under it */
static void run_question(const Statement *line, Way *way, List *next, List *ended) {
    const Node *node = line->node;
    needs_of(node, way);
    const Node *question = line_before(line) ? NULL : now_is(node, way);
    way->unclear |= !question; /* what the line before it gives */
    forget_set(way, node), may_change(way, node);
    Way *yes = another(way);
    if (question) know(&yes->facts, it_is(question)), know(&way->facts, it_is_not(question));
    List inside = {0};
    push(&inside, yes);
    run_lines(&line->block, &inside, ended);
    each(Way, one, &inside) push(next, one);
    push(next, way);
}

/* ---- lines */
static void run_line(const Statement *line, Way *way, List *next, List *ended) {
    here.line = line->line;
    if (!line->node) way->unclear = true, push(next, way);
    else if (line->question) run_question(line, way, next, ended);
    else run_one(line->node, way, next, ended);
}
void run_lines(const List *lines, List *ways, List *ended) {
    size_t most = now.word ? WAYS : WAYS_OF_PROGRAM;
    each(const Statement, line, lines) {
        List next = {0};
        each(Way, way, ways) run_line(line, way, &next, ended);
        if (next.length > most) {
            Way *one = as_one(&next);
            next = (List){0};
            push(&next, one);
        }
        *ways = next;
    }
}

/* ---- a body, when what its word needs holds */
static Kinds *kinds_of_names(const Body *body) { /* what each can hold in any of its functions */
    size_t names = body->scope.names.length;
    Kinds *kinds = take((names + 1) * sizeof *kinds);
    each(const Instance, one, &now.types->instances)
        for (size_t n = 0; one->body == body && n < names; n++) kinds[n] |= one->variables[n];
    return kinds;
}
List ways_through(Word *word, const Body *body) {
    here = (Place){.scope = &body->scope, .kinds = kinds_of_names(body), .line = word ? word->line : NULL, .asks = true};
    Way *start = take(sizeof *start);
    start->names = take((body->scope.names.length + 1) * sizeof *start->names);
    if (word) {
        const Node *call = call_of(word);
        for (int n = 0; n < word->takes; n++) start->names[n] = call->at[n];
        know_needs(&start->facts, word);
    }
    List ways = {0}, ended = {0};
    push(&ways, start);
    run_lines(&body->lines, &ways, &ended);
    each(Way, way, &ways) push(&ended, way);
    return ended;
}
