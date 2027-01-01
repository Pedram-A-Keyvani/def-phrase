/* A def proves the lines under its `Proofs:` once, for every value, before anything runs, and with proven phrases alone. What it
 * cannot show by itself it asks of whoever uses it, as a need. So a proof is a chain: each phrase in it has its own proof, down to
 * the words in C, whose lines are taken as they are.
 *
 *     each line asks a question, of the places of its word and what it gives                      questions.c
 *     the lines of the def, and of the program, are gone through as they would run                running.c
 *     on each way through them something is known, of what each name stands for                   ways.c
 *     a phrase gives a value, and what its word proves is known of it                             gives.c
 *     what it needs has to follow from what is known there                                        needed.c
 *     and of a loop is known what stays so each time around                                       loops.c
 *     a line that does not hold at the end of every way is told, with the reason                  unproven.c
 *     `def-phrase proofs` prints them all                                                         proven.c
 *
 * Here each def is proven, once, and in the order they need each other. What follows from what is known: ../follows/. */
#include "through.h"
#include "unproven.h"

Proving *now_proving(void) { return now.of; }
static bool is_being_proven(const Word *word) { return word->proving && word->proving->state == BEING_PROVEN; }

/* ---- the lines of a def, and its ways */
static bool needs_a_call_ended(Word *line) { return line->about_result || at_the_end(told_by(line).when); }
static bool says_itself_in_proofs(Word *word) {
    each(Word, line, promises(word)) {
        const Told told = told_by(line);
        if ((told.said && calls(told.said, word)) || (told.when && calls(told.when, word))) return true;
    }
    return false;
}
/* whether one was found not to hold that calls of itself were taken to prove */
static bool prove_each_line(Word *word) {
    each(Word, line, &word->promises) line->proven = false;
    const List ways = ways_through(word, word->body);
    bool taken_wrongly = false;
    each(Word, line, &word->promises) {
        if (!line->why_not) {
            line->why_not = why_not_proven(word, line, &ways);
            taken_wrongly |= line->why_not && needs_a_call_ended(line);
        }
        line->proven = !line->why_not;
    }
    return taken_wrongly;
}
static void prove_lines(Word *word) { /* a call of itself is taken to give what the lines say; when one is not proven, all are seen again without it */
    Proving *of = word->proving;
    of->of_itself = says_itself_in_proofs(word);
    do of->uses = of->unshown = (List){0}; while (prove_each_line(word));
}
static bool all_proven(const Word *word) {
    each(const Word, line, &word->promises) if (!line->proven) return false;
    return word->promises.length;
}

/* ---- a def. It may be needed in the middle of another, and two that need each other prove nothing: the one that waits for
 * the other is seen again when that is done */
static bool waits_for_another(const Word *word) { return !all_proven(word) && now.waits && now.waits != word && is_being_proven(now.waits); }
static void put_off(Word *word) {
    word->proving->state = NOT_SEEN, word->proving->waits = now.waits;
    each(Word, line, &word->promises) line->why_not = NULL;
}
static void prove_def(Word *word) {
    const Place place = here;
    const Now outer = now;
    Proving *of = word->proving;
    *of = (Proving){.state = BEING_PROVEN};
    now.word = word, now.of = of, now.waits = NULL;
    if (!word->body) promise_read(now.program, word);
    prove_lines(word);
    here = place, now.word = outer.word, now.of = outer.of;

    if (waits_for_another(word)) { put_off(word); return; } /* and so does the one that needs it */
    now.waits = outer.waits;
    of->state = all_proven(word) && !of->unshown.length ? PROVEN : NOT_PROVEN;
}
static bool prove(Word *word) {
    if (!word->proving) word->proving = take(sizeof *word->proving);
    Proving *of = word->proving;
    if (of->state == PROVEN || of->state == NOT_PROVEN) return of->state == PROVEN;
    if (word->does == CCODE) of->state = word->proofs.length ? PROVEN : NOT_PROVEN;
    else if (of->waits && is_being_proven(of->waits)) now.waits = of->waits;
    else prove_def(word);
    return of->state == PROVEN;
}
/* a phrase may be used in a proof once it is proven; one that is being proven now is not yet */
bool usable(Word *word) {
    if (word == now.word) return true;
    if (!is_being_proven(word)) return prove(word);
    now.waits = word;
    return false;
}

/* ---- the whole program */
/* the lines of a word in C are taken as true: one that cannot be, by what the words in it answer and prove, is refused */
static void refuse_impossible(Word *word) {
    each(Word, line, promises(word)) {
        const Told told = told_by(line);
        if (!told.said || at_the_end(told.when)) continue;
        List facts = {0};
        if (told.when) know(&facts, it_is(told.when));
        if (shown_here(it_is_not(told.said), &facts)) fail(asking_line(line), "this cannot be so: what the words in it answer, and what is proven of them, say the opposite");
    }
}
static void prove_program(Program *program, const Body *main) {
    if (!program->proving) program->proving = take(sizeof *program->proving);
    now.word = NULL, now.of = program->proving;
    for (size_t w = 0; w < program->words.length; w++) { /* it may grow, as the words of a library are read */
        Word *word = program->words.at[w];
        if (word->does == CCODE && !word->line->words_of && in_app(program, word)) refuse_impossible(word);
    }
    ways_through(NULL, main);
}
/* every def of the app, and those of the libraries it uses, whose needs are asked while running when they are not shown */
void prove_all(const Types *types) {
    Program *program = types->program;
    now.types = types, now.program = program;
    for (size_t w = 0; w < program->words.length; w++) { /* it may grow */
        Word *word = program->words.at[w];
        if (word->does == TREE && word->body && in_app(program, word)) prove(word);
    }
    each(const Instance, instance, &types->instances) if (instance->word && !instance->word->promise_of) prove(instance->word);
    prove_program(program, ((const Instance *)types->instances.at[0])->body);
}
