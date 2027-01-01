/* The places of a word, and whether its lines use them. */
#include <string.h>
#include "places.h"
#include "entries.h"
#include "facts.h"
#include "phrases.h"
#include "resources.h"
#include "texts.h"

/* ---- places a word says something of, a bit for each */
unsigned places_named(const Word *word, const List *names) {
    unsigned bits = 0;
    if (!names->length) return 0; /* most words have none */
    for (int n = 0; n < word->takes; n++)
        each(const char, name, names) if (word->names[n] && same(word->names[n], name)) bits |= 1u << n;
    return bits;
}
unsigned block_places(const Word *word) { return word->places.known ? word->places.block : places_named(word, &word->block); }
unsigned later_places(const Word *word) { return word->places.known ? word->places.later : places_named(word, &word->block) | places_named(word, &word->later); }
unsigned changed_places(const Word *word) { return word->does == TREE ? places_named(word, &word->changed) : 0; }
int decides_place(const Word *word) {
    if (word->places.known) return word->places.decides;
    for (int n = 0; word->decides && n < word->takes; n++)
        if (word->names[n] && same(word->names[n], word->decides)) return n;
    return -1;
}

/* ---- words written in another
 * Such a word has the places of that one too, those that it or a word beside it says: they are no part of its phrase, and each
 * sentence that says it gives its own. INSIDE are the first lines of the words in one body. */
static const char *phrase_in(Loading *loading, const Line *header) {
    const char *phrase = header->text;
    language_of(loading, header, header->text, &phrase);
    return phrase;
}
/* whether the lines under LINE may say PHRASE: they have its own words, all but one of them, which a question may say another way */
static bool may_say(const Line *line, const char *phrase) {
    const Tokens tokens = tokens_of(line, phrase);
    int own = 0, missed = 0;
    for (int t = 0; t < tokens.length; t++) {
        if (tokens.at[t].kind != WORD || is_argument(tokens.at[t])) continue;
        own++;
        if (!mentioned(&line->below, tokens.at[t].text)) missed++;
    }
    return missed <= (own > 1 ? 1 : 0);
}
static bool has_token(const Line *line, const char *phrase, const char *text) {
    const Tokens tokens = tokens_of(line, phrase);
    for (int t = 0; t < tokens.length; t++) if (same(tokens.at[t].text, text)) return true;
    return false;
}
/* the first line at or after HEADER that has a body: words in a row share that of the last */
static const Line *body_shared(const List *inside, size_t header) {
    for (size_t i = header; i < inside->length; i++) {
        const Line *line = inside->at[i];
        if (line->below.length) return line;
    }
    return NULL;
}
/* whether the word with the HEADER needs the place NAME of the one around it: it says it, or says a word beside it that does.
 * ASKED: the headers already looked at */
static bool needs_place(Loading *loading, const List *inside, size_t header, const char *name, List *asked) {
    const Line *line = inside->at[header];
    if (has_item(asked, line)) return false;
    push(asked, (void *)line);
    if (has_token(line, phrase_in(loading, line), name)) return false; /* its own */
    const Line *body = body_shared(inside, header);
    if (!body) return false;
    if (mentioned(&body->below, name) || said_by_sign(&body->below, name)) return true;
    for (size_t i = 0; i < inside->length; i++) {
        const Line *beside = inside->at[i];
        if (has_item(asked, beside) || !may_say(body, phrase_in(loading, beside))) continue;
        if (needs_place(loading, inside, i, name, asked)) return true;
    }
    return false;
}
static bool any_needs(Loading *loading, const List *inside, const char *name) {
    for (size_t i = 0; i < inside->length; i++) {
        List asked = {0};
        if (needs_place(loading, inside, i, name, &asked)) return true;
    }
    return false;
}
static bool word_needs(Loading *loading, const Word *word, const char *name) {
    const List *inside = &word->within->inside;
    for (size_t i = 0; i < inside->length; i++) {
        List asked = {0};
        if (((const Line *)inside->at[i])->number == word->line->number) return needs_place(loading, inside, i, name, &asked);
    }
    return false;
}
static bool says(const Word *word, const char *name) { return mentioned(&word->line->below, name) || mentioned(&word->inside, name); }

static void take_place(Word *word, int n) {
    const Word *outer = word->within;
    const char *name = outer->names[n];
    if (later_places(outer) & 1u << n) {
        if (says(word, name)) fail(word->line, "%s of `%s` is not worked out before that word runs, so a word in it cannot have it", name, outer->line->text);
        return;
    }
    if (word->takes == 8) fail(word->line, "a word takes eight values at most, with those of the word it is in");
    word->around |= 1u << word->takes;
    word->names[word->takes++] = name;
}
void add_places_around(Loading *loading, Word *word, const Entry *language) {
    const Word *outer = word->within;
    bool c = word->reads == BODY_VERSIONS && !word->translated; /* C has the kinds of its places written, so only those of its phrase */
    if (!outer || (c && language->body)) return; /* what its language makes of it is its own */
    for (int n = 0; n < outer->takes; n++) {
        const char *name = outer->names[n];
        if (place_called(word, name)) continue;
        if (c && says(word, name))
            fail(word->line, "%s is a place of `%s`: C has only the places of its own phrase, so write %s in this one too", name, outer->line->text, name);
        if (!c && word_needs(loading, word, name)) take_place(word, n);
    }
}

/* ---- a place that nothing uses is more likely an abbreviation */
const char *literal_flag(const Program *program, const Line *line, const char *name) {
    each(const Declared, entry, &program->declared) {
        bool reached = !line || uses(line->source, entry->home) || (line->also && uses(line->also, entry->home));
        if (!entry->says_literal || !reached) continue;
        Text said = {0};
        for (int t = 0; t < entry->words.length; t++) add(&said, "%s%s", t ? " " : "", is_named(entry->words.at[t]) ? name : entry->words.at[t].text);
        return said.at;
    }
    return NULL;
}
static bool is_used(Loading *loading, const Word *word, int n) {
    const char *name = word->names[n];
    const List *body = &word->line->below;
    bool has_no_value = (word->written | word->around) & 1u << n || n == word->naming - 1; /* a name that gets what it gives */
    return is_slot(name, NULL) || has_no_value || mentioned(body, name) || any_needs(loading, &word->inside, name) || said_by_sign(body, name);
}
static _Noreturn void not_used(const Loading *loading, const Word *word, const char *name) {
    each(const Line, need, &word->needs)
        if (mentioned_in(need, name)) fail(need, "%s is an argument that only this line uses, and it is further in than the body, so it is no line of it: write it as far in as the rest", name);
    const char *flag = literal_flag(loading->program, word->line, name);
    const char *help = flag ? form(". If it is part of the phrase, write `%s` right under it, further in than the body", flag) : "";
    fail(word->line, "%s is an argument, but the body never uses it%s", name, help);
}
void places_used(Loading *loading, const Word *word) {
    const List *body = &word->line->below;
    if (body->length && ((const Line *)body->at[0])->wrong) return; /* what it uses is not known */
    for (int n = 0; n < word->takes; n++) if (!is_used(loading, word, n)) not_used(loading, word, word->names[n]);
}

/* ---- a place C cannot name is called by the numbers of its characters there (`X₂` is `X_U2082`): nothing else may have that name */
void places_apart_in_c(const Word *word) {
    for (int n = 0; n < word->takes; n++) {
        const char *name = word->names[n], *in_c = c_name(name);
        if (same(name, in_c)) continue;
        for (int m = 0; m < word->takes; m++)
            if (m != n && same(c_name(word->names[m]), in_c)) fail(word->line, "%s and %s are both `%s` in C: call one of them something else", name, word->names[m], in_c);
        if (mentioned(&word->line->below, in_c)) fail(word->line, "%s is `%s` in C, and the C of this word has that name already: call one of them something else", name, in_c);
    }
}
