/* A line as a choice: one of its answers is so. `C when Q` is C, or not Q; `C when both P and Q` is C, or not P, or not Q. What is
 * proven of a word holds where its needs do, so that one of those is not so is an answer as well. */
#include "choices.h"

bool add_answers(Choice *choice, const Node *node, bool truth) {
    const Known one = plain_known(node, truth);
    if (!is_call(one.node)) return false;
    bool is_choice = one.node->word->answers == (one.truth ? ASKS_OR : ASKS_AND);
    if (is_choice) return add_answers(choice, one.node->at[0], one.truth) && add_answers(choice, one.node->at[1], one.truth);
    if (choice->length == MOST_ANSWERS) return false;
    choice->one[choice->length++] = one;
    return true;
}
static bool add_needs(Program *program, Choice *choice) {
    each(Word, line, needs_asked(choice->from)) {
        const Node *when, *need = said_by_line(program, line, &when);
        if (!need || when || !add_answers(choice, need, false)) return false;
    }
    return true;
}
static Choice *choice_of(Program *program, Word *word, Word *line) { /* NULL when it is none */
    const Node *when, *said = said_by_line(program, line, &when), *call = call_of(word);
    if (!said || line->of_body) return NULL;
    Choice *choice = take(sizeof *choice);
    choice->from = word, choice->line = line;
    bool is = add_answers(choice, with_result(line, said, call), true) && (!when || add_answers(choice, with_result(line, when, call), false));
    return is && add_needs(program, choice) ? choice : NULL;
}
static bool is_defined(const Program *program, const Word *word) { /* and not made for one use */
    return word->number >= 0 && (size_t)word->number < program->words.length && program->words.at[word->number] == word;
}
/* Worked out when it is first spoken of: the lines of most words of a library are never read. */
const List *choices_of(Program *program, Word *word) {
    if (word->choices_known) return &word->choices;
    word->choices_known = true;
    bool speaks_of_inside = block_places(word) || (word->sets_name && later_places(word)); /* what one with lines under it, or a name of its own, says holds in those, not here */
    if (!is_defined(program, word) || speaks_of_inside) return &word->choices;
    each(Word, line, promises(word)) {
        Choice *choice = choice_of(program, word, line);
        if (choice) push(&word->choices, choice);
    }
    return &word->choices;
}
