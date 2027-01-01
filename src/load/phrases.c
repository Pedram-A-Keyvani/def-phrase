/* How the phrase of a word is written. `add ITEM to LIST` is words of its own, `add` and `to`, and places, in capitals. What is
 * no letter of English and stands right beside a place is a sign: `NUMBER²` is `NUMBER` and `²`. A sign can be a place too,
 * when a flag of the word calls it by a name: `ⁿ is N`. */
#include <string.h>
#include "phrases.h"
#include "texts.h"
#define LONGEST_PHRASE 64
enum { MOST_PLACES = 8 };

/* ---- names of places */
bool is_slot(const char *text, int *number) { /* A0, A1, ... */
    if (text[0] != 'A' || text[1] < '0' || text[1] > '7' || text[2]) return false;
    if (number) *number = text[1] - '0';
    return true;
}

static bool is_capital(char c) { return c >= 'A' && c <= 'Z'; }
static bool is_high(char c) { return (unsigned char)c >= 0x80; } /* of a letter that is not English */
static bool is_subscript(const char *s) { /* `₀` to `₉`: X₂ */
    return !strncmp(s, "\xE2\x82", 2) && (unsigned char)s[2] >= 0x80 && (unsigned char)s[2] <= 0x89;
}
bool is_argument(Token token) {
    if (token.kind != WORD && token.kind != STRING && token.kind != SIGN) return false;
    if (!is_capital(token.text[0])) return false;
    for (const char *c = token.text; *c; c++) {
        if (is_subscript(c)) { c += 2; continue; }
        if (*c != '_' && !is_capital(*c) && !(*c >= '0' && *c <= '9')) return false;
    }
    return true;
}
/* how many letters at S, up to END, are of a place's name: capitals, digits, `_` and subscripts */
static size_t place_length(const char *s, const char *end) {
    const char *at = s;
    while (at < end) {
        if (end - at > 2 && is_subscript(at)) { at += 3; continue; }
        if (*at != '_' && !is_capital(*at) && !(at > s && *at >= '0' && *at <= '9')) break;
        at++;
    }
    return at - s;
}

/* ---- signs: each is a token of its own */
/* Where TOKEN is cut in three: a sign, its place, a sign. False when it has no sign beside a place. */
static bool cut_at_signs(Token token, const char *cuts[4]) {
    if (token.kind != WORD) return false;
    const char *s = token.text, *end = s + token.length, *place = s;
    while (place < end && is_high(*place) && !place_length(place, end)) place++;
    const char *rest = place + place_length(place, end);
    if (rest == place || !is_capital(*place)) return false;
    if (place == s && rest == end) return false; /* the place alone */
    for (const char *c = rest; c < end; c++) if (!is_high(*c)) return false;
    cuts[0] = s, cuts[1] = place, cuts[2] = rest, cuts[3] = end;
    return true;
}
/* the files that see the word take the sign apart in their lines too */
static void sign_known(const Word *word, const Line *line, const Tokens *tokens, int t, const char *text) {
    const Token *token = &tokens->at[t], *before = t ? token - 1 : NULL;
    Sign sign = {.text = token->text, .before = true, .place = "", .phrase = text, .home = line->source};
    if (before) sign.before = before->at + before->length != token->at;
    for (size_t i = 0; i + 1 < word->signs.length; i += 2)
        if (same(word->signs.at[i], token->text)) sign.place = word->signs.at[i + 1];
    add_sign(&sign);
}
static Tokens signs_apart(const Word *word, const Line *line, const char *text) {
    Tokens tokens = tokens_of(line, text), out = {take((3 * tokens.length + 1) * sizeof(Token)), 0};
    for (int t = 0; t < tokens.length; t++) {
        const Token token = tokens.at[t];
        const char *cuts[4];
        if (!cut_at_signs(token, cuts)) { out.at[out.length++] = token; continue; }
        for (int part = 0; part < 3; part++) {
            int length = cuts[part + 1] - cuts[part], at = token.at + (int)(cuts[part] - cuts[0]);
            if (length) out.at[out.length++] = (Token){part == 1 ? WORD : SIGN, copy(cuts[part], length), at, length};
        }
    }
    for (int t = 0; t < out.length; t++)
        if (out.at[t].kind == SIGN) sign_known(word, line, &out, t, text);
    return out;
}
/* `ⁿ is N`: the sign ⁿ of the phrase is the place N */
static void signs_named(const Word *word, const Line *line, Tokens *phrase) {
    for (size_t i = 0; i + 1 < word->signs.length; i += 2) {
        const char *sign = word->signs.at[i], *name = word->signs.at[i + 1];
        if (!is_high(*sign)) fail(line, "there is no flag `%s is %s`", sign, name);
        bool there = false;
        for (int t = 0; t < phrase->length; t++) {
            Token *token = &phrase->at[t];
            if (token->kind == SIGN && same(token->text, sign)) token->text = name, there = true;
        }
        if (!there || place_length(name, name + strlen(name)) != strlen(name))
            fail(line, "`%s is %s` calls a sign of the phrase by a name in capitals, as `ⁿ is N` does for `NUMBERⁿ`: here no such sign stands right beside a place, or the name is not in capitals", sign, name);
    }
}

/* ---- places */
static bool has_text(const List *texts, const char *text) {
    each(const char, one, texts) if (same(one, text)) return true;
    return false;
}
static bool is_place(const Word *word, Token token) { return is_argument(token) && !has_text(&word->literal, token.text); }

/* which place NAME is: one that has it already, as in another phrase of the word, or the next */
static int place_for(const Word *word, const Line *line, const char *name) {
    for (int n = 0; n < MOST_PLACES; n++)
        if (!word->names[n] || same(word->names[n], name)) return n;
    fail(line, "a phrase takes eight arguments at most");
}
/* what flags said of a place by its name, before the phrase was read */
static void place_known(Word *word, int n, Token token) {
    const char *name = word->names[n];
    for (size_t i = 0; i + 1 < word->signs.length && token.kind == SIGN; i += 2)
        if (same(word->signs.at[i + 1], name)) word->sign[n] = word->signs.at[i];
    if (has_text(&word->its_name, name)) word->written |= 1u << n;
    if (word->has_its_name && same(word->has_its_name, name)) word->naming = n + 1;
}
/* Each place of the phrase gets its number, as A0, A1, ... Where all are written so, the number says which is which; with other
 * names, they count from the left. */
static void places_numbered(Word *word, const Line *line, Tokens *phrase) {
    bool named = false;
    for (int t = 0; t < phrase->length; t++) named |= is_place(word, phrase->at[t]) && !is_slot(phrase->at[t].text, NULL);
    for (int t = 0; t < phrase->length; t++) {
        Token *token = &phrase->at[t];
        if (!is_place(word, *token)) continue;
        int n = 0;
        if (named) n = place_for(word, line, token->text);
        else is_slot(token->text, &n);
        word->names[n] = token->text;
        if (named) token->text = form("A%d", n);
        place_known(word, n, *token);
    }
}
/* every place of the word is there, once, with a word beside them */
static void places_checked(Word *word, const Line *line, const Tokens *phrase) {
    bool has_word = false, seen[MOST_PLACES] = {0};
    for (int t = 0, n; t < phrase->length; t++) {
        const Token *token = &phrase->at[t];
        if (!is_slot(token->text, &n)) { has_word = true; continue; }
        if (seen[n]) fail(line, "%s is there twice", token->text);
        seen[n] = true;
        if (n + 1 > word->takes) word->takes = n + 1;
        if (token->kind == STRING || token->kind == SIGN) has_word = true; /* "A0" takes a written text only, and a sign that is a place is itself */
    }
    if (!has_word) fail(line, "a phrase needs a word of its own");
    for (int n = 0; n < word->takes; n++)
        if (!seen[n]) fail(line, "%s is missing from the phrase", word->names[n] ? word->names[n] : form("A%d", n));
}
static void no_marks(const Line *line, const Tokens *phrase) {
    for (int t = 0; t < phrase->length; t++) {
        const Token *token = &phrase->at[t];
        if (token->kind == STRING || !strchr("()[],", token->text[0]) || token->text[1]) continue;
        fail(line, "`%s` is not part of a phrase: brackets and commas group a line", token->text);
    }
}

void add_phrase(Word *word, Line *line, const char *text) {
    Tokens *phrase = take(sizeof *phrase);
    *phrase = signs_apart(word, line, text);
    signs_named(word, line, phrase);
    if (phrase->length > LONGEST_PHRASE) fail(line, "the phrase is too long");
    places_numbered(word, line, phrase);
    places_checked(word, line, phrase);
    no_marks(line, phrase);
    push(&word->patterns, phrase);
    push(&word->headers, line);
}

/* ---- a phrase as a text again */
const char *place_text(const Word *word, Token slot) {
    int n = 0;
    is_slot(slot.text, &n);
    return slot.kind == SIGN && word->sign[n] ? word->sign[n] : word->names[n];
}
bool beside(const Tokens *phrase, int t) {
    const Token *token = &phrase->at[t], *before = t ? token - 1 : NULL;
    return before && (token->kind == SIGN || before->kind == SIGN) && before->at + before->length == token->at;
}
const char *phrase_of(const Word *word, const Tokens *phrase) {
    Text said = {0};
    for (int t = 0; t < phrase->length; t++) {
        const Token token = phrase->at[t];
        bool place = token.kind != STRING && is_slot(token.text, NULL);
        add(&said, "%s%s", t && !beside(phrase, t) ? " " : "", place ? place_text(word, token) : token.text);
    }
    return said.at;
}
const char *phrase_text(const Word *word, size_t k) { /* a `.` at the end is written right after the last word */
    const char *said = phrase_of(word, word->patterns.at[k]);
    int length = strlen(said);
    return length > 2 && same(said + length - 2, " .") ? form("%.*s.", length - 2, said) : said;
}
