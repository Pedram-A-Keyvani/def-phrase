/* Sentences as records. What one says is a number, a text or a name as it is written, or a phrase:
 *
 *     Say 2 + 3.      word      the number of `say VALUE`
 *                     written   "Say ", "VALUE", ""        what is written, and the names of the places in it, by turns
 *                     given     VALUE: what `2 + 3` says
 *                     under     the places that are lines, each with its sentences */
#include "sentences.h"
#include "../load/records.h"

void tell_block(Text *out, int depth, const List *lines) {
    add_list(out, depth, "block");
    each(const Line, line, lines) {
        add_table(out, depth + 1, "");
        add_number(out, depth + 2, "line", line->number);
        add_text(out, depth + 2, "text", line->text);
        tell_block(out, depth + 2, &line->below);
    }
}

typedef struct { Text *out; const Line *line; Tokens tokens; int *said; } Telling;

/* ---- what is written, from a token to before another */
static int starts_at(const Telling *telling, int token) { return telling->tokens.at[token].at; }
static int ends_at(const Telling *telling, int token) { return starts_at(telling, token - 1) + telling->tokens.at[token - 1].length; }
static const char *written_between(const Telling *telling, int from, int to) { /* two letters */
    return to > from ? copy(telling->line->text + from, to - from) : "";
}
static int last_of(const Telling *telling, const Node *node) { return node->to < telling->tokens.length ? node->to : telling->tokens.length; }
static const char *written(const Telling *telling, const Node *node) {
    const int to = last_of(telling, node);
    return node->from < to ? written_between(telling, starts_at(telling, node->from), ends_at(telling, to)) : "";
}

/* ---- the places in it, from left to right */
static int place_at(const Node *node, int token) { /* the one that starts there, or -1 */
    for (int n = 0; n < node->length && n < node->word->takes; n++) {
        const Node *value = node->at[n];
        if (value && value->what != BLOCK && value->from == token && value->to > token && value->to <= node->to) return n;
    }
    return -1;
}
static int next_place(const Telling *telling, const Node *node, int *token) { /* at TOKEN or after it, which is then where it starts */
    for (const int to = last_of(telling, node); *token < to; ++*token) {
        int n = place_at(node, *token);
        if (n >= 0) return n;
    }
    return -1;
}

/* ---- what a phrase says */
static void tell_said(const Telling *telling, int depth, const char *name, const Node *node);
static void tell_written(const Telling *telling, int depth, const Node *node) {
    Text *out = telling->out;
    const int to = last_of(telling, node);
    add_list(out, depth, "written");
    int token = node->from, at = token < to ? starts_at(telling, token) : 0;
    for (int n; (n = next_place(telling, node, &token)) >= 0; token = node->at[n]->to) {
        add_item(out, depth + 1, written_between(telling, at, starts_at(telling, token)));
        add_item(out, depth + 1, node->word->names[n]);
        at = ends_at(telling, node->at[n]->to);
    }
    add_item(out, depth + 1, node->from < to ? written_between(telling, at, ends_at(telling, to)) : "");
}
static void tell_given(const Telling *telling, int depth, const Node *node) {
    add_table(telling->out, depth, "given");
    int token = node->from;
    for (int n; (n = next_place(telling, node, &token)) >= 0; token = node->at[n]->to) tell_said(telling, depth + 1, node->word->names[n], node->at[n]);
}
static void tell_under(const Telling *telling, int depth, const Node *node) {
    add_table(telling->out, depth, "under");
    for (int n = 0; n < node->length && n < node->word->takes; n++) {
        const Node *value = node->at[n];
        if (value && value->what == BLOCK) tell_sentences(telling->out, depth + 1, node->word->names[n], &value->block, telling->said);
    }
}
static void tell_said(const Telling *telling, int depth, const char *name, const Node *node) {
    if (!is_call(node)) { add_text(telling->out, depth, name, written(telling, node)); return; }
    const int number = node->word->number;
    if (number >= 0) telling->said[number] = 1;
    add_table(telling->out, depth, name);
    add_text(telling->out, depth + 1, "word", form("%d", number));
    tell_written(telling, depth + 1, node);
    tell_given(telling, depth + 1, node);
    tell_under(telling, depth + 1, node);
}

/* ---- a sentence */
static void tell_each(Text *out, int depth, const List *statements, int *said);
static void tell_sentence(Text *out, int depth, const Statement *statement, int *said) {
    const Line *line = statement->line;
    const Telling telling = {out, line, tokens_of(line, line->text), said};
    add_table(out, depth, "");
    add_number(out, depth + 1, "line", line->number);
    add_text(out, depth + 1, "text", line->text);
    if (line->source && in_library(line->source)) add_text(out, depth + 1, "path", line->source->path);
    add_truth(out, depth + 1, "asks", statement->question);
    tell_said(&telling, depth + 1, "says", statement->node);

    add_list(out, depth + 1, "sentences"); /* those under it */
    tell_each(out, depth + 2, &statement->block, said);
    tell_each(out, depth + 2, &statement->node->block, said);
}
static void tell_each(Text *out, int depth, const List *statements, int *said) {
    each(const Statement, statement, statements) if (statement->node) tell_sentence(out, depth, statement, said);
}
void tell_sentences(Text *out, int depth, const char *name, const List *statements, int *said) {
    add_list(out, depth, name);
    tell_each(out, depth + 1, statements, said);
}
