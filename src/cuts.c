/* The C of a word that is written where it is used, cut where the compiler has something to put in it: a place, `where`, or
 * a verb such as GIVE(PLACE). It is cut once, when the word is loaded, and what the C does with the name it sets and with
 * the list it fills is told by the cuts. Writing the C (write/in_place.c) goes through them, and never reads the text again. */
#include "inside.h"
#include <ctype.h>
#include <string.h>

typedef struct { const char *at; Word *word; Version *version; } Cutting; /* at: what is still to be cut */

static bool name_char(char c) { return isalnum((unsigned char)c) || c == '_'; }
static bool named_so(const char *name, const char *text, size_t length) { return strlen(name) == length && !strncmp(name, text, length); }
static int place_at(const Word *word, const char *text, size_t length) {
    for (int n = 0; n < word->takes; n++) if (named_so(word->names[n], text, length)) return n;
    return -1;
}
/* past the C text or letter at AT, with its quotes */
static const char *past_quotes(const char *at) {
    const char *end = at + 1;
    while (*end && *end != *at) end += *end == '\\' && end[1] ? 2 : 1;
    return *end ? end + 1 : end;
}
/* the `)` that closes the `(` at OPEN, or NULL */
static const char *closing(const char *open) {
    int depth = 0;
    for (const char *at = open; *at; at = *at == '"' || *at == '\'' ? past_quotes(at) : at + 1) {
        if (*at == '(') depth++;
        else if (*at == ')' && !--depth) return at;
    }
    return NULL;
}
static Cut *cut_added(Cutting *c, CutKind kind, const char *text, size_t length) {
    Cut *cut = take(sizeof *cut);
    *cut = (Cut){kind, -1, copy(text, length), -1};
    push(&c->version->cuts, cut);
    return cut;
}

/* ---- the verbs. `takes` is what stands in its brackets, for the error that says it is something else */

typedef struct Verb { const char *name; CutKind kind; const char *takes, *form; bool (*fits)(const Cutting *c, int place); } Verb;
static bool is_given(const Cutting *c, int place) { return c->version->gives_places & 1u << place; }
static bool is_later(const Cutting *c, int place) { return later_places(c->word) & ~block_places(c->word) & 1u << place; }
static bool is_an_end(const Cutting *c, int place) { return c->word->ends && is_later(c, place); }
static bool is_its_name(const Cutting *c, int place) { return !c->word->sets_name || c->word->sets_name == place + 1; }
static const Verb verbs[] = {
    {"GIVE", GIVES, "a place that this C is said to give", "PLACE", is_given},
    {"ADD", ADDS, "a later place, whose values go in the list the word gives", "PLACE", is_later},
    {"TRY", TRIES, "a later place", "PLACE", is_later},
    {"END", ENDS, "a later place of a word that ends, or nothing", "PLACE", is_an_end},
    {"SET", SETS_NAME, "the place that has its name", "NAME, VALUE", is_its_name},
    {"SETS", IS_SET, "the place that has its name", "NAME", is_its_name},
};
static const Verb *verb_named(const char *text, size_t length) {
    for (size_t v = 0; v < sizeof verbs / sizeof *verbs; v++) if (named_so(verbs[v].name, text, length)) return &verbs[v];
    return NULL;
}
/* VERB(PLACE), or SET(PLACE, VALUE) */
static void cut_verb(Cutting *c, const Verb *verb) {
    const Line *line = c->version->line;
    const char *open = c->at + strspn(c->at, " "), *close = *open == '(' ? closing(open) : NULL;
    const char *comma = close && verb->kind == SETS_NAME ? memchr(open, ',', close - open) : NULL;
    if (!close || (verb->kind == SETS_NAME && !comma)) fail(line, "write %s(%s)", verb->name, verb->form);
    const char *name = open + 1 + strspn(open + 1, " "), *inside = copy(open + 1, close - open - 1);
    int place = place_at(c->word, name, (comma ? comma : close) - name);
    bool nothing = verb->kind == ENDS && c->word->ends && name == close;
    if (!nothing && (place < 0 || !verb->fits(c, place))) fail(line, "%s takes %s: %s(%s)", verb->name, verb->takes, verb->name, inside);
    c->at = close + 1;
    Cut *cut = cut_added(c, verb->kind, "", 0);
    cut->place = place;
    if (verb->kind == ADDS) {
        if (c->version->adds && c->version->adds != place + 1) fail(line, "one place's values go in the list the word gives, and this C adds those of %s and of %s", c->word->names[c->version->adds - 1], c->word->names[place]);
        c->version->adds = place + 1;
    }
    if (verb->kind == SETS_NAME) {
        const char *value = comma + 1 + strspn(comma + 1, " ");
        int from = place_at(c->word, value, close - value);
        cut->text = copy(comma + 1, close - comma - 1), cut->from = from == place ? -1 : from;
        c->word->sets_name = place + 1;
        if (cut->from >= 0) c->word->set_from = cut->from;
    }
}
/* what the C from FROM names there: a verb with its brackets, a place, or `where`; false for any other name, which is C's own */
static bool cut_name(Cutting *c, const char *from, const char *name) {
    size_t length = c->at - name;
    const Verb *verb = verb_named(name, length);
    int place = place_at(c->word, name, length);
    if (!verb && place < 0 && !named_so("where", name, length)) return false;
    if (name > from) cut_added(c, AS_IT_IS, from, name - from);
    bool worked_out = verb && verb->kind == GIVES && c->version->gives && !c->version->gives_places; /* GIVE(x): the C works x out */
    if (verb && !worked_out) cut_verb(c, verb);
    else cut_added(c, verb ? GIVES : place >= 0 ? A_PLACE : A_SITE, name, length)->place = verb ? -1 : place;
    return true;
}
static void cut_all(Cutting *c) {
    const char *from = c->at;
    while (*c->at) {
        const char *name = c->at;
        while (name_char(*c->at)) c->at++;
        if (c->at > name) { if (cut_name(c, from, name)) from = c->at; }
        else c->at = *c->at == '"' || *c->at == '\'' ? past_quotes(c->at) : c->at + 1;
    }
    if (c->at > from) cut_added(c, AS_IT_IS, from, c->at - from);
}

/* ---- what the cuts tell of the word */

/* how far in the line starts whose C goes on after CUT, when nothing else is on it yet; else -1 */
static int line_starts(const Cut *cut) {
    if (cut->kind != AS_IT_IS) return -1;
    const char *line = strrchr(cut->text, '\n');
    line = line ? line + 1 : cut->text;
    size_t indent = strspn(line, " ");
    return line[indent] ? -1 : (int)indent;
}
/* A block on a line of its own right after one that is only SET(NAME, ...), as far in: the name is surely set in its lines. */
static void surely_set(const Word *word, Version *version) {
    Cut **cuts = (Cut **)version->cuts.at;
    for (size_t n = 0; n + 4 < version->cuts.length; n++) {
        const Cut *before = cuts[n], *set = cuts[n + 1], *between = cuts[n + 2], *block = cuts[n + 3];
        if (set->kind != SETS_NAME || block->kind != A_PLACE || !(block_places(word) & 1u << block->place)) continue;
        if (*cuts[n + 4]->text == '\n' && line_starts(before) >= 0 && line_starts(before) == line_starts(between) && strchr(between->text, '\n') == strrchr(between->text, '\n'))
            version->set_before |= 1u << block->place;
    }
}
static bool starts_with_set(const Version *version) {
    Cut **cuts = (Cut **)version->cuts.at;
    return version->cuts.length > 1 && !cuts[0]->text[strspn(cuts[0]->text, " \n")] && cuts[1]->kind == SETS_NAME;
}
/* whether the C asks what the name it sets has now */
static bool asks_its_name(const Word *word, const Version *version) {
    int name = word->sets_name - 1;
    each(Cut, cut, &version->cuts) {
        if (cut->kind == A_PLACE && cut->place == name) return true;
        if (cut->kind == SETS_NAME && has_name(cut->text, word->names[name])) return true;
    }
    return false;
}
/* A place outside a verb: a value, a block, or, when it is worked out later, a question or a step. */
static void places_fit(const Word *word, const Version *version) {
    each(Cut, cut, &version->cuts) {
        const char *given = cut->kind == A_PLACE ? version->given[cut->place] : NULL;
        if (given && later_places(word) & ~block_places(word) & 1u << cut->place && !same_text(given, "bool") && !same_text(given, "nothing"))
            fail(version->line, "a later place outside GIVE and END is a question, a `bool`, or a step, `nothing`: %s", cut->text);
    }
}

bool has_name(const char *code, const char *name) {
    size_t length = strlen(name);
    for (const char *at = strstr(code, name); at; at = strstr(at + 1, name))
        if ((at == code || !name_char(at[-1])) && !name_char(at[length])) return true;
    return false;
}
void as_written(Text *out, const List *lines) {
    each(Line, line, lines) add(out, "%*s%s\n", line->indent, "", line->text), as_written(out, &line->below);
}
void cut_apart(Word *word) {
    List codes = {0}; /* of char: the C of each version */
    bool here = later_places(word) || word->ends; /* it is written where it is used, and not as a function */
    each(Version, version, &word->versions) {
        Text code = {0};
        as_written(&code, &version->line->below);
        push(&codes, code.at ? code.at : "");
        here |= has_name(codes.at[codes.length - 1], "SET");
    }
    word->set_from = -1;
    if (!here) return;
    word->sets_first = true;
    for (size_t v = 0; v < codes.length; v++) {
        Cutting c = {codes.at[v], word, word->versions.at[v]};
        cut_all(&c);
        places_fit(word, c.version), surely_set(word, c.version);
        word->sets_first &= starts_with_set(c.version);
        if (c.version->adds && (!c.version->gives || !same_text(c.version->gives, "list"))) fail(c.version->line, "ADD(PLACE) puts a value in the list the word gives, and this C gives none");
    }
    each(Version, version, &word->versions) word->reads_name |= word->sets_name && asks_its_name(word, version);
}
