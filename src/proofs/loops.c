/* Loops: a word with lines under it, which may run any number of times. What is known in them is what stays so each time around.
 *
 * That may be a line under `Proofs:` about a name of the body, or one about what the def gives, said of a name instead. All that hold
 * before the loop are taken to be so, and the lines are gone through once. What is not so then is left out, and it is done again with
 * the rest, until all of them are: those stay so, however often it goes around. */
#include "through.h"

/* ---- what may stay so */
typedef struct {
    Word *line;
    int result; /* the name that is said to be the result, when the line is about that */
    bool out;
} Stays;

static int name_at(const Stays *stays, int place) { /* the name of the body that a place of the line is, or -1 */
    const Word *line = stays->line;
    if (line->about_result && place == line->takes - 1) return stays->result;
    return line->body_name[place] - 1;
}
static Told told_now(const Stays *stays, Way *way) {
    const Node *places[9] = {0};
    int takes = stays->line->takes;
    for (int p = 0; p < takes; p++) if (name_at(stays, p) >= 0) places[p] = stands_for(way, name_at(stays, p));
    return told_with(told_by(stays->line), places, takes);
}
static bool still_so(const Stays *stays, Way *way) { return told_is_shown(told_now(stays, way), &way->facts); }
static bool speaks_of_changed(const Stays *stays, const Way *before, const Way *after) { /* of a name that the loop sets */
    const Node *said = told_by(stays->line).said;
    for (int p = 0; said && p < stays->line->takes; p++) {
        int name = name_at(stays, p);
        if (name >= 0 && before->names[name] != after->names[name] && speaks_of(said, p)) return true;
    }
    return false;
}
static void add_if_changed(List *all, Stays stays, const Way *before, const Way *after) {
    if (!speaks_of_changed(&stays, before, after)) return;
    Stays *kept = take(sizeof *kept);
    *kept = stays;
    push(all, kept);
}
static List may_stay(const Way *before, const Way *after) {
    List all = {0};
    if (!now.word) return all;
    each(Word, line, promises(now.word)) {
        promise_read(now.program, line);
        if (line->about_result)
            for (size_t name = now.word->takes; name < here.scope->names.length; name++) add_if_changed(&all, (Stays){.line = line, .result = name}, before, after);
        else if (line->of_body) add_if_changed(&all, (Stays){.line = line}, before, after);
    }
    return all;
}
/* of what the def gives there may be another name that stays, so it is not said of one */
static void tell_why(const Stays *stays, const char *why) { if (here.asks && !stays->line->about_result) stays->line->why_not = why; }
static List so_before(const List *all, Way *before) {
    List stays = {0};
    each(Stays, one, all) {
        if (still_so(one, before)) push(&stays, one);
        else tell_why(one, form("it does not hold before the loop at line %d", here.line->number));
    }
    return stays;
}
static void know_stays(Way *way, const List *stays) { each(const Stays, one, stays) know(&way->facts, known_of(told_now(one, way))); }

/* ---- once around */
typedef struct {
    const Node *node;
    const Node *question; /* that decides which of its lines run: the first on a yes, the second on a no; or NULL */
    Way *before;
    const Way *any;       /* any time around: what it sets is not known */
    List stays;
} Loop;

static void know_in_lines(const Loop *loop, Way *way) { /* what the word says holds in them */
    const Node *node = loop->node;
    unsigned later = later_places(node->word);
    each(Word, line, promises(node->word)) {
        const Told told = told_by(line);
        if (!told.said || told.when) continue;
        const Node *places[9] = {0};
        for (int p = 0; p < node->length; p++) {
            bool each_time = p == node->naming - 1 || has_bit(later, p);
            if (node->at[p]->what != BLOCK) places[p] = now_is(node->at[p], each_time ? way : loop->before);
        }
        know(&way->facts, it_is(filled_in(told.said, places, 9)));
    }
}
static List once_around(const Loop *loop, const Node *block, int nth, List *ended) {
    Way *way = another(loop->any);
    forget_set(way, loop->node), may_change(way, loop->node);
    know_stays(way, &loop->stays);
    if (loop->question && nth < 2) know(&way->facts, plain_known(loop->question, nth == 0));
    know_in_lines(loop, way);
    List ways = {0};
    push(&ways, way);
    const Line *line = here.line;
    run_lines(&block->block, &ways, ended);
    here.line = line;
    return ways;
}

/* ---- again and again, until all that is taken to be so is so after it */
static void leave_out_of(const List *stays, const List *ways) {
    each(Stays, one, stays) each(Way, way, ways) if (!one->out) one->out = !still_so(one, way);
}
static void try_around(const Loop *loop) { /* nothing is asked yet, and no way out of it counts */
    bool asks = here.asks;
    List unused = {0};
    here.asks = false;
    for (int p = 0, nth = 0; p < loop->node->length; p++) {
        if (loop->node->at[p]->what != BLOCK) continue;
        const List ways = once_around(loop, loop->node->at[p], nth++, &unused);
        leave_out_of(&loop->stays, &ways);
    }
    here.asks = asks;
}
static List left_in(const List *stays) {
    List left = {0};
    each(Stays, one, stays) {
        if (!one->out) push(&left, one);
        else tell_why(one, form("it holds before the loop at line %d, but nothing shows that it still does after going around it", here.line->number));
    }
    return left;
}
static bool leaves_some_out(Loop *loop) {
    size_t before = loop->stays.length;
    try_around(loop);
    loop->stays = left_in(&loop->stays);
    return loop->stays.length < before;
}
void go_around(const Node *node, Way *way, List *next, List *ended) {
    int decides = decides_place(node->word);
    Loop loop = {.node = node, .any = way};
    loop.question = decides >= 0 ? now_is(node->at[decides], way) : NULL;
    loop.before = another(way);
    forget_set(way, node), may_change(way, node);
    const List all = may_stay(loop.before, way);
    loop.stays = so_before(&all, loop.before);
    while (loop.stays.length && leaves_some_out(&loop)) continue;

    for (int p = 0, nth = 0; p < node->length; p++) if (node->at[p]->what == BLOCK) once_around(&loop, node->at[p], nth++, ended);
    know_stays(way, &loop.stays);
    know_ended(node, way);
    way->unclear = true;
    push(next, way);
}

/* ---- a line about names of the body, where the def ends */
const char *not_so_where_it_ends(Word *line, const List *ways) {
    const Stays stays = {.line = line};
    each(const Way, one, ways) {
        bool all_set = true; /* a way that never set them has nothing to show */
        for (int p = 0; p < line->takes; p++) all_set &= name_at(&stays, p) < 0 || one->names[name_at(&stays, p)];
        if (all_set && !still_so(&stays, another(one))) return "nothing proven shows it where the def ends";
    }
    return NULL;
}
