/* What a line asks: a need of a word, or a line under its `Proofs:`. Each is made a word of its own, whose one line it is, so that it
 * is read as the lines of its word are, and its places are theirs. */
#include "questions.h"
#include "ways.h"

/* ---- the places of a line under `Proofs:`, which may speak of more than the word's own
 * A new name in capitals is any value, and a name of the body is what the body sets it to. */
enum { MOST_PLACES = 7 };
static bool has_place(const Word *asked, const char *name) {
    for (int n = 0; n < asked->takes; n++) if (same(asked->names[n], name)) return true;
    return asked->takes >= MOST_PLACES; /* no room for more */
}
static void add_any_value(Word *asked, const char *name) {
    if (has_place(asked, name)) return;
    asked->names[asked->takes++] = name;
    asked->any_value = true;
}
static void add_name_of_body(Word *asked, const char *name, int n) {
    if (has_place(asked, name)) return;
    asked->body_name[asked->takes] = n + 1;
    asked->names[asked->takes++] = name;
    asked->of_body = true;
}
static bool in_capitals(const char *text) { return !text[strspn(text, "ABCDEFGHIJKLMNOPQRSTUVWXYZ")]; }
static void add_named(Word *asked, Word *word, const char *text) {
    if (in_capitals(text)) {
        if (text[1]) add_any_value(asked, text);
        return;
    }
    const Body *body = word->does == TREE ? body_of(word) : NULL;
    for (size_t n = word->takes; body && n < body->scope.names.length; n++)
        if (same(body->scope.names.at[n], text) && !global_of(&body->scope, n)) add_name_of_body(asked, text, n);
}
static void add_places(Word *asked, Word *word, const Line *line) {
    const Tokens tokens = tokens_of(line, line->text);
    for (int t = 0; t < tokens.length; t++) if (tokens.at[t].kind == WORD) add_named(asked, word, tokens.at[t].text);
}

/* ---- the word of a question */
static Word *question_of(Word *word, Line *said) {
    Line *line = take(sizeof *line);
    *line = *word->line, line->below = (List){0};
    push(&line->below, said);

    Word *asked = take(sizeof *asked);
    *asked = *word;
    asked->line = line, asked->promise_of = word, asked->number = -1;
    asked->body = NULL, asked->proving = NULL, asked->thinness = 0;
    asked->choices = (List){0}, asked->choices_known = false;
    asked->proofs = asked->promises = asked->needs = asked->needed = asked->changed = (List){0};
    if (word->does == CCODE) asked->does = TREE, asked->reads = BODY_WORDS, asked->answers = ASKS_NOTHING, asked->as_c = NULL;
    return asked;
}
const List *promises(Word *word) {
    for (size_t i = word->promises.length; i < word->proofs.length; i++) {
        Line *said = word->proofs.at[i];
        Word *asked = question_of(word, said);
        add_places(asked, word, said);
        push(&word->promises, asked);
    }
    return &word->promises;
}
const List *needs_asked(Word *word) {
    for (size_t i = word->needed.length; i < word->needs.length; i++) push(&word->needed, question_of(word, word->needs.at[i]));
    return &word->needed;
}
const Line *asking_line(const Word *asked) { return asked->line->below.at[0]; }

/* ---- what it says */
Told told_by(Word *line) {
    Told told;
    told.said = said_by_line(now.program, line, &told.when);
    return told;
}
Told told_with(Told told, const Node *const *places, int takes) {
    return (Told){filled_in(told.said, places, takes), told.when ? filled_in(told.when, places, takes) : NULL};
}
Known known_of(Told told) {
    Known known = it_is(told.said);
    known.when = told.when;
    return known;
}
bool at_the_end(const Node *when) { return when && is_call(when) && when->word->is_end; }
bool speaks_of(const Node *node, int place) {
    if (node->what == VARIABLE) return node->variable == place;
    for (int i = 0; i < node->length; i++) if (speaks_of(node->at[i], place)) return true;
    return false;
}

/* ---- what it says of what its word gives: by `the result`, or by the word's own phrase, `A is odd` in a line under `def A is odd` */
static bool says_itself(const Node *node, const Word *word) {
    if (!is_call(node) || node->word != word) return false;
    for (int p = 0; p < node->length; p++) if (node->at[p]->what != VARIABLE || node->at[p]->variable != p) return false;
    return true;
}
bool says_of_itself(const Node *node, const Word *word) {
    if (says_itself(node, word)) return true;
    for (int i = 0; i < node->length; i++) if (says_of_itself(node->at[i], word)) return true;
    return false;
}
static const Node *for_itself(const Node *node, const Word *word, const Node *gives) {
    if (says_itself(node, word)) return gives;
    if (!node->length) return node;
    Node *made = take(sizeof *made);
    *made = *node, made->at = take(node->length * sizeof *made->at);
    for (int i = 0; i < node->length; i++) made->at[i] = (Node *)for_itself(node->at[i], word, gives);
    return made;
}
Told told_of_what_it_gives(Told told, const Word *line, const Word *word, const Node *gives) {
    const Node *said = for_itself(with_result(line, told.said, gives), word, gives);
    return (Told){said, told.when ? for_itself(with_result(line, told.when, gives), word, gives) : NULL};
}

/* ---- as a person would write it */
static void spell(Text *out, const Node *node);
static void spell_part(Text *out, const Node *part) {
    bool inside = is_call(part) && part->length;
    if (inside) add(out, "(");
    spell(out, part);
    if (inside) add(out, ")");
}
static void spell_call(Text *out, const Node *call) {
    const Tokens *phrase = call->word->patterns.at[0];
    for (int i = 0, n; i < phrase->length; i++) {
        if (i) add(out, " ");
        if (is_slot(phrase->at[i].text, &n)) spell_part(out, call->at[n]);
        else add(out, "%s", phrase->at[i].text);
    }
}
static void spell(Text *out, const Node *node) {
    if (is_call(node)) spell_call(out, node);
    else if (node->what == STRING_VALUE) add(out, "\"%s\"", node->text);
    else add(out, "%s", node->text ? node->text : node->what == LIST_VALUE ? "[...]" : "...");
}
const char *spelled(const Node *node) {
    Text out = {0};
    spell(&out, node);
    return out.at;
}
const char *spelled_known(Known known) {
    const char *said = spelled(known.node), *is = strstr(said, " is ");
    if (known.truth) return said;
    bool plain = is && !strchr(said, '(');
    return plain ? form("%.*s is not %s", (int)(is - said), said, is + 4) : form("not (%s)", said);
}
