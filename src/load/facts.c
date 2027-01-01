/* Facts: what a hook says of a word or of a line, `WORD["ends"] is true`. Here is what the kernel does for each that it knows;
 * any other is kept for the language that reads the line. */
#include <ctype.h>
#include <stddef.h>
#include <string.h>
#include "facts.h"
#include "texts.h"

static const char *kept_text(const char *text) { return copy(text, strlen(text)); }

/* ---- a line of a hook that says a fact */
/* with or without the dot of a sentence: a file may say facts before any language reads it */
Tokens fact_tokens(const Line *line) {
    Tokens t = tokens_of(line, line->text);
    if (t.length && same(t.at[t.length - 1].text, ".")) t.length--;
    return t;
}
/* A number, a text, true or false, or a name of the entry: that, and such a name in a text, is what it took. NULL for anything else. */
static const char *value_said(Token value, const char *const *names, const char *const *took) {
    if (value.kind == NUMBER) return value.text;
    if (value.kind == WORD) {
        for (int n = 0; n < 8; n++)
            if (names[n] && took[n] && same(value.text, names[n])) return took[n];
        return same(value.text, "true") ? "1" : same(value.text, "false") ? "0" : NULL;
    }
    if (value.kind != STRING) return NULL;
    const char *text = value.text;
    for (int n = 0; n < 8; n++)
        if (names[n] && took[n]) text = replaced(text, names[n], took[n]);
    return text;
}
bool fact_said(const Line *line, const Slot *slot, const char *const *took, Said *said) {
    const Tokens t = fact_tokens(line);
    bool adding = t.length == 7 && same(t.at[0].text, "add") && same(t.at[2].text, "to"); /* add VALUE to NAME [ "FACT" ] */
    bool setting = t.length == 6 && same(t.at[4].text, "is");                             /* NAME [ "FACT" ] is VALUE */
    if ((!adding && !setting) || line->below.length) return false;
    const Token *name = &t.at[adding ? 3 : 0];
    if (!same(name[0].text, slot->name) || !same(name[1].text, "[") || name[2].kind != STRING || !same(name[3].text, "]")) return false;
    const char *value = value_said(t.at[adding ? 1 : 5], slot->arguments, took);
    *said = (Said){name[2].text, value, adding, line};
    return value;
}
bool only_facts(const Slot *slot) {
    Said said;
    each(Line, line, &slot->code->below) if (!fact_said(line, slot, slot->arguments, &said)) return false;
    return true;
}

/* ---- facts kept for a language */
const char *fact_in(const List *facts, const char *name) {
    for (size_t i = facts->length; i--;) { /* the last said */
        const FactKept *kept = facts->at[i];
        if (same(kept->name, name)) return kept->value;
    }
    return NULL;
}
void keep_fact(List *facts, const char *name, const char *value, const Line *line) {
    FactKept *kept = take(sizeof *kept);
    *kept = (FactKept){kept_text(name), kept_text(value), line};
    push(facts, kept);
}

/* ---- facts of a word */
/* Those that say one thing of it each, and where they are kept. What sets more than that is in `set_fact`. */
typedef struct {
    const char *name;
    enum { A_TRUTH, A_NAME, NAMES /* a List of char, that `add` adds to */ } is;
    size_t at;
} WordFact;
static const WordFact word_facts[] = {
    {"literal", NAMES, offsetof(Word, literal)},      /* words in capitals that are part of the phrase */
    {"is its name", NAMES, offsetof(Word, its_name)}, /* places whose value is the name written there, as a text */
    {"signs", NAMES, offsetof(Word, signs)},          /* signs that are places, each with what the place is called */
    {"indented", NAMES, offsetof(Word, block)},       /* places that are the lines under the line */
    {"later", NAMES, offsetof(Word, later)},          /* places worked out where the word's C uses them */
    {"is changed", NAMES, offsetof(Word, changed)},   /* places that are the caller's names, which the word sets */
    {"decides", A_NAME, offsetof(Word, decides)},
    {"ends", A_TRUTH, offsetof(Word, ends)},
    {"stops", A_TRUTH, offsetof(Word, stops)},
    {"own", A_TRUTH, offsetof(Word, own)},
    {"in c", A_TRUTH, offsetof(Word, in_c)},          /* what the language that reads its body finds there is C */
    {"outside", A_TRUTH, offsetof(Word, outside)},
    {"is the result", A_TRUTH, offsetof(Word, is_result)},
    {"is the end", A_TRUTH, offsetof(Word, is_end)},
};
static const WordFact *word_fact(const char *name) {
    for (size_t f = 0; f < sizeof word_facts / sizeof *word_facts; f++)
        if (same(word_facts[f].name, name)) return &word_facts[f];
    return NULL;
}

int place_called(const Word *word, const char *name) {
    for (int n = 0; n < word->takes; n++)
        if (word->names[n] && same(word->names[n], name)) return n + 1;
    return 0;
}
static bool is_name_in_c(const char *name) {
    if (!isalpha((unsigned char)*name) && *name != '_') return false;
    for (const char *c = name; *c; c++)
        if (!isalnum((unsigned char)*c) && *c != '_') return false;
    return true;
}
bool set_fact(Word *word, const char *field, const char *value) {
    if (!strcmp(field, "has its name")) {
        word->has_its_name = *value ? kept_text(value) : NULL;
        word->naming = place_called(word, value);
    } else if (!strcmp(field, "c name")) {
        if (!is_name_in_c(value)) return false;
        word->c_name = kept_text(value);
    } else if (!strcmp(field, "reads")) {
        if (!*value) return false;
        if (same(value, "nothing")) word->reads = BODY_NONE;
        else word->does = TREE, word->reads = BODY_WORDS, word->reader = value; /* the language that reads it */
    } else if (!strcmp(field, "is not mine")) word->declined = same(value, "1"); /* a statement's: the line is not one of it */
    else if (!strcmp(field, "literal")) word->literal = (List){0};              /* the items of these three follow */
    else if (!strcmp(field, "lines")) word->said = (List){0};
    else if (!strcmp(field, "instead")) word->instead = (List){0};
    else return false;
    return true;
}
void add_to_fact(Word *word, const char *field, const char *value) {
    if (!strcmp(field, "literal")) push(&word->literal, unescaped(value));
    if (!strcmp(field, "lines")) push(&word->said, unescaped(value)), word->translated = true;
    if (!strcmp(field, "instead")) push(&word->instead, unescaped(value));
}

/* VALUE is a name, or several: `add "A B" to WORD["later"]` */
static void add_names(Word *word, List *names, const Said *said) {
    if (!said->adding) *names = (List){0};
    char *words = copy(said->value, strlen(said->value)), *rest;
    for (char *one = strtok_r(words, " ", &rest); one; one = strtok_r(NULL, " ", &rest)) push(names, one);
    if (names == &word->signs && names->length % 2)
        fail(said->line, "`signs` takes a sign and what its place is called: `add \"ⁿ N\" to WORD[\"signs\"]`");
}
static void do_word_fact(Hook *hook, const Said *said) {
    Word *word = hook->word;
    const WordFact *known = word_fact(said->fact);
    void *at = known ? (char *)word + known->at : NULL;
    if (known && known->is == NAMES) { add_names(word, at, said); return; }
    if (known && said->adding) fail(said->line, "`%s` is one value: write `WORD[\"%s\"] is ...`, not `add`", said->fact, said->fact);
    if (known && known->is == A_TRUTH) { *(bool *)at = same(said->value, "1"); return; }
    if (known) { *(const char **)at = kept_text(said->value); return; }
    if (!said->adding && set_fact(word, said->fact, said->value)) return;
    if (same(said->fact, "c name") || same(said->fact, "reads")) fail(said->line, "a word has no fact `%s` that can be set to `%s`", said->fact, said->value);
    keep_fact(&word->facts, said->fact, said->value, said->line);
}

/* ---- facts of a line, which a statement says */
static void links_with(Hook *hook, const Said *said) {
    for (const char *c = said->value; *c; c++)
        if (!isalnum((unsigned char)*c) && !strchr("+-_.", *c)) fail(said->line, "a library of C is said by its name alone, as `sqlite3`: not `%s`", said->value);
    push(&hook->program->links, (void *)said->value);
}
static void runs_around(List *wraps, const Line *line, const char *kernel) {
    if (!line->below.length) fail(line, "the lines to run go under this one");
    Wrap *made = take(sizeof *made);
    *made = (Wrap){line, kernel};
    push(wraps, made);
}
/* the line is kept in its place for the language that reads it */
static void left_to_language(Hook *hook, const Said *said) {
    if (!hook->in_program) fail(said->line, "a library holds words only: write this in a program, or in a word");
    List *main = &hook->program->main;
    bool there = main->length && main->at[main->length - 1] == hook->line;
    if (!there) push(main, hook->line);
}
static void do_line_fact(Hook *hook, const Said *said) {
    Line *line = hook->line;
    Source *file = line->source;
    bool yes = same(said->value, "1");
    const char *fact = said->adding ? "" : said->fact; /* the kernel's are all set, and never added to */
    if (!strcmp(fact, "shared c")) { if (yes) push(&hook->program->shared, line); }
    else if (!strcmp(fact, "hook c")) { if (yes) push(&file->hook_c, line); }
    else if (!strcmp(fact, "runs first")) runs_around(&file->runs_first, line, said->value);
    else if (!strcmp(fact, "runs last")) runs_around(&file->runs_last, line, said->value);
    else if (!strcmp(fact, "links with")) links_with(hook, said);
    else if (!strcmp(fact, "is not mine")) hook->declined = yes;
    else if (!strcmp(fact, "title of")) fail(line, "`%s` is a title: it goes over lines of a word's body", line->text);
    else left_to_language(hook, said);
}

void do_fact(Hook *hook, const Said *said) {
    if (same(said->fact, "instead")) { /* a line to read in the place of this one */
        if (!said->adding) fail(said->line, "lines are added one after another: `add \"...\" to %s[\"instead\"]`", hook->word ? "WORD" : "LINE");
        push(&hook->instead, (void *)said->value);
    } else if (hook->word) do_word_fact(hook, said);
    else do_line_fact(hook, said);
}
