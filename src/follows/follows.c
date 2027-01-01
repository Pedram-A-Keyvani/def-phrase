/* What follows from what is known. To show a goal, it is taken not to be so, and something is then found both so and not so.
 *
 *     what a line says, with values in its places                                    filled.c
 *     each line under a `Proofs:` is a choice of answers, one of which is so         choices.c
 *     the goal and the facts speak of things: values, and questions about them       world.c
 *     when all answers of a choice but one are known not to be so, the last is       last.c
 *     what is known of the kind of a value, and of numbers, says more                kinds_asked.c, numbers.c
 *     only phrases that are the same each time are reasoned of                       steady.c
 *
 * A phrase stays closed: only its own lines say what it means, and only when they are proven (proofs/). The word whose lines are being
 * proven is the one that is opened. Here the facts are put in, and each is taken up in turn, until nothing is new. */
#include <stdlib.h>
#include "last.h"
#include "numbers.h"

enum { MOST_FOLLOWED = 250000 };

/* ---- the body of the word whose lines are proven, when it is one line: a call of it is so when that is */
typedef struct {
    const Node *body; /* NULL when it is not opened */
    Known line;       /* the same, without its `not` */
    const Node *call;
} Opened;
static Opened opened_body(Word *word) {
    const Node *body = word ? one_line(word) : NULL;
    if (!body || calls(body, word)) return (Opened){0};
    return (Opened){body, plain_known(body, true), call_of(word)};
}

/* ---- the choices to use: those of the words that the goal and its facts speak of, and of the words those speak of. What another word
 * says of itself would only be said of values nobody asked it of */
static void speak_of(const Node *node) {
    if (is_call(node)) spoken_of(node->word);
    for (int i = 0; i < node->length; i++) if (node->at[i]->what != BLOCK) speak_of(node->at[i]);
}
static void speak_of_known(const Known *known) {
    speak_of(known->node);
    if (known->when) speak_of(known->when);
}
/* of its own lines, those proven so far; and those about what it gives, for a call of itself in its lines, which ended before this one does */
static bool may_use(const Choice *choice, const Opened *opened) {
    const Word *line = choice->line;
    if (choice->from != world->word || line->proven) return true;
    return !opened->body && line->about_result && !line->why_not && !world->word->proving->of_itself;
}
static void add_choice(const Choice *choice) {
    push(&world->choices, (void *)choice);
    if (choice->length == 1) return;
    for (int answer = 0; answer < choice->length; answer++) {
        const Known *one = &choice->one[answer];
        Answer_of *made = take(sizeof *made);
        *made = (Answer_of){choice, answer};
        push(&spoken_of(one->node->word)->answers[is_so(one->truth)], made);
    }
}
static int as_defined(const void *a, const void *b) { return (*(const Word *const *)a)->number - (*(const Word *const *)b)->number; }
static void add_choices(const Opened *opened) {
    List words = {0};
    for (size_t i = 0; i < world->spoken.length; i++) { /* it grows */
        Word *word = ((Phrase *)world->spoken.at[i])->word;
        const List *choices = choices_of(world->program, word);
        if (choices->length) push(&words, word);
        each(const Choice, choice, choices)
            for (int o = 0; may_use(choice, opened) && o < choice->length; o++) speak_of(choice->one[o].node);
    }
    if (words.length) qsort(words.at, words.length, sizeof *words.at, as_defined);
    each(Word, word, &words) each(const Choice, choice, &word->choices) if (may_use(choice, opened)) add_choice(choice);
}

/* ---- the values that the places of a line may be: what a question is about, and the numbers the lines speak of */
static bool is_question(const Node *node) { return is_call(node) && (node->word->answers != ASKS_NOTHING || compares(node->word)); }
static void add_values(const Node *node) {
    for (int i = 0; is_call(node) && i < node->length; i++) {
        const Node *part = node->at[i];
        if (part->what == BLOCK) continue;
        if (!is_question(part)) add_value(thing(part));
        add_values(part);
    }
}
static void add_numbers_of_choices(void) {
    each(const Choice, choice, &world->choices)
        for (int o = 0; o < choice->length; o++) {
            const Node *node = choice->one[o].node;
            for (int p = 0; p < node->length; p++) if (node->at[p]->what == INTEGER) add_value(thing(node->at[p]));
        }
}

/* ---- what is known before anything follows */
static void suppose(const Known *known, Is is) {
    if (known->when) { /* so only when something else is */
        Choice *choice = take(sizeof *choice);
        if (add_answers(choice, known->node, known->truth) && add_answers(choice, known->when, false)) add_choice(choice);
        add_values(known->when);
    }
    add_values(known->node);
    if (!known->when) say(thing(known->node), is, GIVEN);
}
static const List *signs_of(const Program *program) { /* of Word: those that compare */
    static List signs;
    static const Program *of;
    static size_t seen;
    if (of != program || seen != program->words.length) {
        of = program, seen = program->words.length, signs = (List){0};
        each(Word, word, &program->words) if (compares(word)) push(&signs, word);
    }
    return &signs;
}
static void compare(int a, int b, double one, double other) {
    each(Word, sign, signs_of(world->program)) {
        Node *call = take(sizeof *call);
        *call = (Node){.what = CALL, .word = sign, .length = 2, .at = take(2 * sizeof *call->at)};
        call->at[0] = (Node *)world->things[a].node, call->at[1] = (Node *)world->things[b].node;
        say(thing(call), is_so(compared(sign, one, other)), GIVEN);
    }
}
static void compare_numbers(void) { /* what numbers that are written say of each other */
    const Numbers *values = &world->values;
    Numbers written = {0};
    double *number = take((values->length + 1) * sizeof *number);
    for (int i = 0; i < values->length; i++)
        if (number_in(world->things[values->at[i]].node, &number[written.length])) add_number(&written, values->at[i]);
    for (int i = 0; i < written.length; i++)
        for (int j = 0; j < written.length; j++) compare(written.at[i], written.at[j], number[i], number[j]);
}

/* ---- what follows from one thing */
static void take_up_two(int n, bool truth) { /* `A and B`, `A or B` */
    const Node *node = world->things[n].node;
    const Known one = plain_known(node->at[0], truth), other = plain_known(node->at[1], truth);
    int a = thing(one.node), b = thing(other.node);
    const Because why = {NULL, &n, 1};
    if (truth == (node->word->answers == ASKS_AND)) {
        say(a, is_so(one.truth), why), say(b, is_so(other.truth), why);
        return;
    }
    if (world->things[a].is == opposite(is_so(one.truth))) say(b, is_so(other.truth), (Because){NULL, (int[]){n, a}, 2});
    if (world->things[b].is == opposite(is_so(other.truth))) say(a, is_so(one.truth), (Because){NULL, (int[]){n, b}, 2});
    Choice *either = take(sizeof *either); /* one of them is so: a choice of its own */
    *either = (Choice){.one = {one, other}, .length = 2};
    add_choice(either);
}
static void open_call(const Opened *opened, int n, bool truth) {
    const Node *node = world->things[n].node;
    const Known line = plain_known(filled_in(opened->body, (const Node *const *)node->at, node->word->takes), truth);
    add_values(line.node);
    say(thing(line.node), is_so(line.truth), (Because){NULL, &n, 1});
}
static void close_call(const Opened *opened, int n, bool truth) { /* its line is known: so is the call */
    int places[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    if (!is_call(opened->line.node) || !matches(opened->line.node, n, places)) return;
    for (int p = 0; p < opened->call->length; p++) if (places[p] < 0) return;
    say(thing_in(opened->call, places), is_so(truth == opened->line.truth), (Because){NULL, &n, 1});
}
static void take_up(const Opened *opened, int n) {
    Thing *thing = &world->things[n];
    Phrase *phrase = thing->phrase;
    if (!phrase) return;
    Is is = thing->is;
    thing->taken_up = true;
    add_number(&phrase->known[is], n);

    if (asks_kind(thing)) say_other_kinds(n);
    if (is_of_two(phrase->word)) take_up_two(n, is == SO);
    if (opened->body && phrase->word == world->word) open_call(opened, n, is == SO);
    if (opened->body) close_call(opened, n, is == SO);
    const List *answers = &phrase->answers[opposite(is)];
    for (size_t i = 0; i < answers->length && world->broken < 0; i++) {
        const Answer_of *found = answers->at[i];
        say_last(found->choice, found->answer, n);
    }
}

/* ---- the words whose lines it took */
static void add_used(int n) {
    Thing *thing = &world->things[n];
    if (thing->is == OPEN) return;
    thing->is = OPEN; /* once */
    List *uses = &now_proving()->uses;
    if (thing->from && thing->from != world->word && !has_item(uses, thing->from)) push(uses, thing->from);
    for (int i = 0; i < thing->reasons; i++) add_used(thing->because[i]);
}

/* ---- a goal */
static bool breaks(Known goal, const List *facts) { /* that it is not so */
    const Opened opened = opened_body(world->word);
    speak_of_known(&goal);
    if (opened.body) speak_of(opened.body);
    each(const Known, fact, facts) speak_of_known(fact);
    add_choices(&opened);

    suppose(&goal, is_so(!goal.truth));
    each(const Known, fact, facts) suppose(fact, is_so(fact->truth));
    add_numbers_of_choices();
    compare_numbers();
    each(const Choice, choice, &world->choices) if (choice->length == 1) say_always(choice);
    for (int next = 0; next < world->fresh.length && world->broken < 0 && world->steps > 0; next++) take_up(&opened, world->fresh.at[next]);

    if (world->broken < 0) return false;
    add_used(world->broken), add_used(world->broken_too);
    return true;
}
static bool is_shown(Program *program, Word *word, Known goal, const List *facts) {
    World here = {.program = program, .word = word, .steps = MOST_FOLLOWED, .broken = -1}, *outer = world; /* a proof may need another */
    world = &here;
    bool holds = breaks(goal, facts);
    world = outer;
    return holds;
}
/* whether GOAL follows from FACTS, in the lines of WORD (NULL for the program's) */
bool shown(Program *program, Word *word, Known goal, const List *facts) {
    goal = plain_known(goal.node, goal.truth);
    if (is_call(goal.node) && goal.node->word->answers == (goal.truth ? ASKS_AND : ASKS_OR)) /* each of the two */
        return shown(program, word, (Known){goal.node->at[0], goal.truth, NULL}, facts) && shown(program, word, (Known){goal.node->at[1], goal.truth, NULL}, facts);
    double answer;
    bool worked = number_in(goal.node, &answer) && (answer != 0) == goal.truth;
    return worked || is_shown(program, word, goal, facts);
}
