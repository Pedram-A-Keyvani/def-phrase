/* What was proven, to be read: `def-phrase proofs`. Each def of the app with each line it proves, and what is not shown; and the lines
 * of a word in C, which are taken as true. */
#include <stdlib.h>
#include "through.h"

typedef struct {
    const Program *program;
    Text out;
    List words;   /* those to tell of */
    size_t held;  /* lines under `Proofs:` of defs, */
    size_t taken; /* lines of words in C, */
    size_t left;  /* and what is not proven or shown */
} Report;

/* ---- which words, those of the file that was asked for first */
static const Source *asked_file;
static int in_files(const void *a, const void *b) {
    const Line *one = (*(const Word *const *)a)->line, *other = (*(const Word *const *)b)->line;
    if (one->source == other->source) return one->number - other->number;
    return one->source == asked_file ? -1 : other->source == asked_file ? 1 : strcmp(one->file, other->file);
}
static bool has_proof(const Word *word) { return word->proving && (word->proofs.length || word->proving->unshown.length); }
static bool is_made_by_line(const Word *word) { return word->line->words_of; } /* `a size has width`: nobody wrote its proof */
static void find_words(Report *all) {
    each(Word, word, &all->program->words) {
        if (!in_app(all->program, word)) continue;
        if (word->does == CCODE) {
            if (!is_made_by_line(word) && (word->answered || promises(word)->length)) push(&all->words, word);
            continue;
        }
        if (word->does != TREE || (is_made_by_line(word) && word->proving && word->proving->state == PROVEN)) continue;
        all->held += word->promises.length;
        if (has_proof(word)) push(&all->words, word);
    }
    asked_file = all->program->top;
    if (all->words.length) qsort(all->words.at, all->words.length, sizeof *all->words.at, in_files);
}

/* ---- a word */
static void tell_taken(Report *all, const Line *line) {
    add(&all->out, "    line %d: `%s` is taken as true\n", line->number, line->text);
    all->taken++;
}
static void tell_line(Report *all, const Word *line) {
    const Line *said = asking_line(line);
    add(&all->out, "    line %d: `%s` ", said->number, said->text);
    if (line->proven) add(&all->out, "is proven\n");
    else add(&all->out, "is not proven: %s\n", line->why_not), all->left++;
}
static void tell_unshown(Report *all, const List *unshown) {
    each(const Unshown, one, unshown) add(&all->out, "    line %d: %s\n", one->line->number, one->said);
    all->left += unshown->length;
}
static void tell_uses(Report *all, const List *uses) {
    const char *before = "    with ";
    bool any = false;
    each(const Word, used, uses) {
        if (used->does != TREE) continue;
        add(&all->out, "%s`%s`", before, phrase_text(used, 0));
        before = ", ", any = true;
    }
    if (any) add(&all->out, "\n");
}
static void tell_word(Report *all, const Word *word) {
    if (word->line->source != all->program->top) add(&all->out, "%s, ", word->line->file);
    add(&all->out, "line %d: %s\n", word->line->number, phrase_text(word, 0));
    if (word->does == CCODE) {
        if (word->answered) tell_taken(all, word->answered);
        each(const Word, line, &word->promises) tell_taken(all, asking_line(line));
        return;
    }
    each(const Word, line, &word->promises) tell_line(all, line);
    tell_unshown(all, &word->proving->unshown);
    tell_uses(all, &word->proving->uses);
}

/* ---- all of them */
static void tell_how_many(Report *all) {
    const char *title = title_of(all->program);
    bool says_something = all->held || all->taken || !*title;
    if (all->taken) add(&all->out, "taken as true: %zu, of words in C, which the compiler does not read\n", all->taken);
    if (all->left) add(&all->out, "not proven: %zu\n", all->left);
    else if (says_something) add(&all->out, "all proven\n");
    else add(&all->out, "all proven: what is needed is shown, but no word here says what it proves, under `%s`\n", title);
}
char *report_proofs(Program *program, size_t *left) {
    Report all = {.program = program};
    find_words(&all);
    each(const Word, word, &all.words) tell_word(&all, word);
    const List *unshown = program->proving ? &program->proving->unshown : &(List){0};
    if (unshown->length) add(&all.out, "the program's lines\n"), tell_unshown(&all, unshown);
    tell_how_many(&all);
    *left = all.left;
    return all.out.at;
}
