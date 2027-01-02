/* The lines of words, read into a tree by the language that reads them. Those of the app are read first, all of them, so that what is
 * wrong in one is said whether it is used or not. Those of a library are read when they are first asked for. */
#include "bodies.h"
#include "walks.h"

static int numbered; /* every node a reader makes has a number: those of a body, from first to last */
static Program *reading; /* the program whose bodies are read */
void kinds_remember(void) { remember(&numbered, sizeof numbered); }
int node_numbered(void) { return ++numbered; }
int node_count(void) { return numbered; }
const char *name_written(const Scope *scope, int name) {
    const char *written = (size_t)name < scope->written.length ? scope->written.at[name] : NULL;
    return written ? written : scope->names.at[name];
}
Global *global_of(const Scope *scope, size_t n) { return n < scope->globals.length ? scope->globals.at[n] : NULL; }

/* ---- the lines of a need, or under `Proofs:`, ask something of the places */
/* what such a line is called in an error */
static const char *asking_line(const Program *program, const Word *word) {
    each(const Word, need, &word->promise_of->needed) if (need == word) return "a line further in than the body is no line of it: it is a flag, or";
    return form("a line under `%s`", title_of(program));
}
static const Node *only_node(const List *lines) { /* NULL for more, or for one with lines under it */
    const Statement *line = lines->length == 1 ? lines->at[0] : NULL;
    return line && !line->question && !line->block.length ? line->node : NULL;
}
/* the kinds a word in C gives, when it is NODE's: the value of a place may be a truth */
static Kinds kinds_answered(const Node *node) {
    Kinds kinds = 0;
    if (!is_call(node) || node->word->does != CCODE) return kinds;
    each(const Version, version, &node->word->versions) kinds |= version->gives && !version->gives_places ? gives(version) : BOOL;
    return kinds;
}
static void must_ask(const Program *program, const Word *word, const Body *body) {
    const Node *node = only_node(&body->lines);
    const Line *line = word->line->below.at[0];
    const char *there = asking_line(program, word);
    if (node && named_by(node) >= 0) fail(line, "`%s` gives a name a value, and %s asks something of the places, as `REST is less than 100` does", line->text, there);
    if (!node || (!is_call(node) && node->what != VARIABLE)) fail(line, "%s asks something of the places, as `REST is less than 100` does", there);
    Kinds kinds = kinds_answered(node);
    if (kinds && !(kinds & BOOL)) fail(line, "%s asks something of the places, as `REST is less than 100` does: this is not a question", there);
}

/* ---- `the result`, and `it ends`: said only there. The result is a place after the word's own, given what the def gave */
static void put_result(Node *node, int at) { /* shared names of the line come after it */
    if (node->what == VARIABLE && node->variable >= at) node->variable++;
    if (is_call(node) && node->word->is_result)
        *node = (Node){.what = VARIABLE, .variable = at, .text = phrase_text(node->word, 0), .id = node->id, .from = node->from, .to = node->to};
    for (int i = 0; i < node->length; i++) put_result(node->at[i], at);
}
static List with_item(const List *items, size_t at, void *item) {
    List all = {0};
    for (size_t n = 0; n < items->length; n++) {
        if (n == at) push(&all, item);
        push(&all, items->at[n]);
    }
    if (at >= items->length) push(&all, item);
    return all;
}
static void add_result_place(Word *word, Body *body, const char *name) {
    Scope *scope = &body->scope;
    size_t at = word->takes;
    put_result(((Statement *)body->lines.at[0])->node, at);
    if (scope->globals.length) scope->globals = with_item(&scope->globals, at, NULL);
    scope->names = with_item(&scope->names, at, (void *)name);
    scope->parameters++;
    word->names[word->takes++] = name, word->about_result = true;
}
static void place_result(const Program *program, Word *word, Body *body) {
    const Line *end_line, *result_line;
    const Word *end = said_in(&body->lines, THE_END, &end_line), *result = said_in(&body->lines, THE_RESULT, &result_line);
    bool asks = word && word->promise_of;
    if (end && !asks) {
        const char *phrase = phrase_text(end, 0);
        fail(end_line, "`%s` is when a word is done, so it is said only under its `%s`, as `QUESTION when %s`", phrase, title_of(program), phrase);
    }
    if (!result) return;
    const char *phrase = phrase_text(result, 0);
    if (!asks) fail(result_line, "`%s` is what the word around it gives, so it is said only under its `%s`", phrase, title_of(program));
    if (word->takes == 8) fail(result_line, "a word with 8 places promises nothing of `%s`", phrase);
    add_result_place(word, body, phrase);
}

/* ---- a body: of a word, or of the program when WORD is NULL */
typedef struct { void (*read)(Hook *), (*done)(Hook *); } Reader; /* hooks of a language */
static Reader reader_of(const Program *program, const Word *word) {
    bool own = word && !(word->promise_of && word->promise_of->does == CCODE); /* what a word in C says of itself is read as the program's lines are */
    if (!own) return (Reader){program->read_lines, program->done_lines};
    if (!word->read) fail(word->line, "no language reads the body of this word: its language needs `hook read`");
    return (Reader){word->read, word->done};
}
/* no lines need no reader */
static void must_have_reader(const Program *program, const Word *word, const List *lines) {
    if (!word) each(const Line, line, lines) if (line->source == program->top) no_reader(line);
    if (lines->length) no_reader(lines->at[0]);
}
static void read_into(Body *body, Program *program, Word *word) {
    if (word && word->unwritten) fail(word->line, "this word runs while compiling before its body is written: its language writes it when the whole file is read. Put the word in a file of its own");
    Scope *scope = &body->scope;
    for (int n = 0; word && n < word->takes; n++) push(&scope->names, (void *)word->names[n]);
    scope->parameters = word ? word->takes : 0;
    Hook hook = {.program = program, .line = word ? word->line : NULL, .word = word, .lines = word ? &word->line->below : &program->main, .scope = scope};

    const Reader reader = reader_of(program, word);
    if (!reader.read) must_have_reader(program, word, hook.lines);
    body->first = node_count() + 1;
    if (reader.read) reader.read(&hook);
    body->lines = hook.read;
    body->last = node_count();

    if (word && word->promise_of) must_ask(program, word, body);
    place_result(program, word, body);
    hook.body = body;
    if (reader.done) reader.done(&hook);
}
Body *read_body(Program *program, Word *word) {
    if (word->body) return word->body;
    word->body = take(sizeof *word->body); /* there from now on: a word may say itself */
    read_into(word->body, program, word);
    return word->body;
}

/* ---- which are read, and when */
static bool speaks_of_the_kernel(const List *lines, const char *name) {
    each(const Line, line, lines) if (reaching(line->text, name) || speaks_of_the_kernel(&line->below, name)) return true;
    return false;
}
bool is_template(const Word *word) { return word->written && speaks_of_the_kernel(&word->line->below, word->line->source->kernel); }
bool in_app(const Program *program, const Word *word) {
    return program->top && word->line->source && home_package(word->line->source) == home_package(program->top);
}
static void start_reading(Program *program) {
    remember(&reading, sizeof reading);
    reading = program;
}
Body *body_of(Word *word) { /* while compiling, only what was called has any */
    bool may_read = word->does == TREE && !word->body && reading && !reading->reached_only;
    return may_read && !is_template(word) ? read_body(reading, word) : word->body;
}
Word *promise_read(Program *program, Word *asked) {
    read_body(program, asked);
    return asked;
}
void read_alone(Program *program, Word *word) {
    start_reading(program);
    if (word->does == TREE && !is_template(word)) read_body(program, word);
}
static void read_with_proofs(Program *program, Word *word) {
    if (word->does != TREE || word->body || program->reached_only || !in_app(program, word)) return; /* or it is read when first called */
    read_body(program, word);
    each(Word, promise, promises(word)) read_body(program, promise);
    each(Word, need, needs_asked(word)) read_body(program, need);
}
/* the words', the program's, and then those of words made while reading */
Body *read_all(Program *program) {
    start_reading(program);
    for (size_t i = 0; i < program->words.length; i++) { /* both lists may grow */
        Word *word = program->words.at[i];
        if (!is_template(word)) read_with_proofs(program, word); /* only what is made of a template is read */
    }
    Body *main = take(sizeof *main);
    read_into(main, program, NULL);
    for (size_t i = 0; i < program->made.length; i++) read_with_proofs(program, program->made.at[i]);
    return main;
}
