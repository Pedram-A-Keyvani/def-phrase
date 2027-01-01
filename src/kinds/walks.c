/* Going through lines, and all that is under them. Each asks one thing: of a line's node, of what is in it, and of the lines below. */
#include "walks.h"

List words_of_program(const Program *program) {
    List words = {0};
    each(Word, word, &program->words) push(&words, word);
    each(Word, word, &program->made) push(&words, word);
    return words;
}

/* ---- whether they set a name */
/* a def that changes the name given to it */
static bool changes_name(const Node *node, int name) {
    unsigned changed = changed_places(node->word);
    for (int n = 0; changed && n < node->word->takes; n++)
        if (has_bit(changed, n) && node->at[n]->what == VARIABLE && node->at[n]->variable == name) return true;
    return false;
}
bool node_sets(Node *node, int name) {
    if (!node) return false;
    if (is_call(node) && (named_by(node) == name || changes_name(node, name))) return true;
    for (int i = 0; i < node->length; i++) if (node_sets(node->at[i], name)) return true;
    return sets(&node->block, name);
}
bool sets(List *lines, int name) {
    each(Statement, line, lines) if (node_sets(line->node, name) || sets(&line->block, name)) return true;
    return false;
}

/* ---- whether they say what only `Proofs:` may */
static const Word *said_in_node(const Node *node, Said what) {
    if (!node) return NULL;
    if (is_call(node) && (what == THE_RESULT ? node->word->is_result : node->word->is_end)) return node->word;
    for (int i = 0; i < node->length; i++) {
        const Word *found = said_in_node(node->at[i], what);
        if (found) return found;
    }
    const Line *under;
    return said_in(&node->block, what, &under);
}
const Word *said_in(const List *lines, Said what, const Line **where) {
    each(const Statement, line, lines) {
        *where = line->line;
        const Word *found = said_in_node(line->node, what);
        if (!found) found = said_in(&line->block, what, where);
        if (found) return found;
    }
    return NULL;
}

/* ---- how often each word is used, by its number: a word made for one use counts for its own */
static void count_lines(const Program *program, const List *lines, int *counts);
static void count_node(const Program *program, const Node *node, int *counts) {
    if (!node) return;
    const Word *word = node->word;
    if (word && word->number >= 0 && (size_t)word->number < program->words.length) counts[word->number]++;
    for (int i = 0; i < node->length; i++) count_node(program, node->at[i], counts);
    count_lines(program, &node->block, counts);
}
static void count_lines(const Program *program, const List *lines, int *counts) {
    each(const Statement, line, lines) {
        count_node(program, line->node, counts);
        count_lines(program, &line->block, counts);
    }
}
static void count_asked(const Program *program, const List *asked, int *counts) {
    each(const Word, one, asked) if (one->body) count_lines(program, &one->body->lines, counts);
}
/* in MAIN and in every body that has been read: all of them here, and while compiling only those the lines came to */
void count_uses(const Program *program, const Body *main, int *counts) {
    count_lines(program, &main->lines, counts);
    const List words = words_of_program(program);
    each(const Word, word, &words) {
        if (word->does == TREE && word->body) count_lines(program, &word->body->lines, counts);
        count_asked(program, &word->promises, counts);
        count_asked(program, &word->needed, counts);
    }
}
