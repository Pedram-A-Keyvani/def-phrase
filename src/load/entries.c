/* Entries: what a library declares.
 *
 *     statement prefer FILES
 *         hook line LINE
 *             LINE["prefer"] is "FILES"
 *
 * The kernel reads `language`, `statement` and `mistake`. Every other word of a line is an entry some library declared, and what
 * it does is its hooks. */
#include <ctype.h>
#include <string.h>
#include "entries.h"
#include "facts.h"
#include "phrases.h"
#include "resources.h"
#include "slots.h"
#include "texts.h"

static bool is(const Entry *entry, const char *kind) { return same(entry->kind, kind); }

/* ---- how an entry is written */
static void written_with(Entry *entry, const Line *line, const char *words) {
    entry->words = tokens_of(line, words);
    memset(entry->arguments, 0, sizeof entry->arguments);
    if (is(entry, "language")) return; /* its name, whatever is in it */
    int n = 0;
    for (int t = 0; t < entry->words.length; t++) {
        if (!is_named(entry->words.at[t])) continue;
        if (n == 8) fail(line, "a pattern takes 8 names in capitals at most");
        entry->arguments[n++] = entry->words.at[t].text;
    }
}
/* the words before the first name in capitals: `prefer` of `prefer FILES` */
static const char *first_words(const Tokens *words) {
    Text first = {0};
    for (int t = 0; t < words->length && !is_named(words->at[t]); t++) add(&first, "%s%s", t ? " " : "", words->at[t].text);
    return first.at;
}

/* ---- its hooks */
/* `hook MOMENT`, alone on its line, with its C below; or, for some, `hook define NAME`, with def-phrase below */
static bool is_hook(Line *line, const char *moment, const char **name) {
    const char *rest, *hook = form("hook %s", moment);
    *name = NULL;
    if (same(line->text, hook)) return true;
    if (!starts(line->text, hook, &rest)) return false;
    bool can_be_told = same(moment, "define") || same(moment, "line") || same(moment, "body");
    const Tokens said = tokens_of(line, rest);
    if (can_be_told && said.length == 1 && is_argument(said.at[0]) && !is_slot(rest, NULL)) { *name = rest; return true; }
    fail(line, "a hook line is `hook define`, `hook body`, `hook line`, `hook read`, `hook lines`, `hook done` or `hook command` with its C below, or `hook define NAME`, `hook body NAME` or `hook line NAME` with def-phrase below");
}
/* A statement says something of its line (`hook line`), or of the word it is written in (`hook define`): that one is a flag. */
static const char *kind_of_statement(const Line *line) {
    bool of_line = false, of_word = false;
    each(Line, field, &line->below) {
        const char *name;
        of_line |= is_hook(field, "line", &name);
        of_word |= is_hook(field, "define", &name);
    }
    if (of_line && of_word) fail(line, "a statement says something of its line, with `hook line`, or of a word, with `hook define`, not both");
    if (!of_line && !of_word) fail(line, "a statement needs `hook line`, or `hook define` when it is said of a word");
    return of_word ? "flag" : "statement";
}
/* An entry has one hook for `define` or `line`, or two: facts in def-phrase, and the C that does what they say. */
static void add_hook(Entry *entry, Slot **place, Slot *made) {
    Slot *other = *place;
    if (!other) { *place = made; return; }
    Slot *told = other->name ? other : made, *c = told == made ? other : made;
    if (!told->name || c->name || !only_facts(told))
        fail(made->code, "an entry has one `%s`, or two: one in def-phrase that only sets facts, and one in C", made->code->text);
    *place = told, entry->does = c;
}
/* the slot of a language for the moment that the line names, with C alone; NULL for no such moment */
static Slot **moment_of(Entry *entry, Line *line) {
    const struct { const char *name; Slot **slot; } moments[] = {
        {"page", &entry->page}, {"read", &entry->read}, {"lines", &entry->lines}, {"done", &entry->done}, {"command", &entry->command}};
    const char *none;
    for (size_t m = 0; m < sizeof moments / sizeof *moments; m++)
        if (is_hook(line, moments[m].name, &none)) return moments[m].slot;
    return NULL;
}
static void add_told_command(Entry *entry, Line *line, const char *said) {
    const char *from = strstr(said, " from ");
    if (!from || !from[strlen(" from ")])
        fail(line, "a command is `hook command`, with its C below, or `hook command NAME from FILE`, with what it does below, in the words of FILE");
    if (!line->below.length) fail(line, "what the command does goes under it, as `Say 1.`");
    push(&entry->told, line);
}

/* ---- the lines under it */
static void read_mistake_line(Entry *entry, Line *line, List *ways) {
    const char *rest;
    if (starts(line->text, "write", &rest)) entry->write = rest;
    else if (starts(line->text, "because", &rest)) entry->because = rest;
    else if (starts(line->text, "words", &rest)) {
        written_with(entry, line, rest);
        push(ways, memcpy(take(sizeof(Tokens)), &entry->words, sizeof(Tokens)));
    } else fail(line, "a mistake has `words`, `write` and `because`");
}
static void read_entry_line(Loading *loading, Entry *entry, Line *line) {
    bool language = is(entry, "language");
    const char *rest, *name;
    Slot **moment;
    if (starts(line->text, "words", &rest)) {
        if (language) fail(line, "only a statement or a mistake is written with `words`");
        written_with(entry, line, rest);
    } else if (starts(line->text, "hook command", &rest)) {
        if (!language) fail(line, "only a language has `hook command`");
        add_told_command(entry, line, rest);
    } else if (is_hook(line, "define", &name)) {
        add_hook(entry, &entry->define, slot_of(loading, line, name, entry->arguments));
    } else if (is_hook(line, "line", &name)) {
        if (!is(entry, "statement")) fail(line, "only a statement has `hook line`");
        add_hook(entry, &entry->line, slot_of(loading, line, name, entry->arguments));
    } else if (is_hook(line, "body", &name)) {
        if (!language) fail(line, "only a language reads a body");
        entry->body = slot_of(loading, line, name, entry->arguments);
    } else if ((moment = moment_of(entry, line))) {
        if (!language) fail(line, "only a language has `%s`", line->text);
        *moment = slot_of(loading, line, NULL, entry->arguments);
    } else fail(line, "an entry has `words` and hooks: `hook define`, `hook body` or `hook line`");
}
/* each way a mistake is written, on a `words` of its own, is one to look for */
static void add_mistakes(Program *program, const Entry *entry, const Line *line, List ways) {
    if (!entry->write || !entry->because) fail(line, "a mistake needs `write`, what the line means, and `because`, why");
    if (!ways.length) push(&ways, (void *)&entry->words);
    each(Tokens, words, &ways) {
        Mistake *mistake = take(sizeof *mistake);
        *mistake = (Mistake){*words, entry->write, entry->because, entry->home};
        push(&program->mistakes, mistake);
    }
}

/* ---- what its hooks say of it */
/* The facts that a hook in def-phrase sets to what it took (`LINE["prefer"] is "FILES"`), each and then its value: a language's
 * reader can then know such a line wherever it is written. */
static List facts_of(const Entry *entry) {
    List facts = {0};
    if (entry->body) push(&facts, "written by"), push(&facts, (void *)entry->name); /* a language's `hook body` writes its bodies */
    const Slot *slot = is(entry, "language") ? entry->define : entry->line;
    if (!slot || !slot->name) return facts;
    each(Line, line, &slot->code->below) {
        const Tokens t = fact_tokens(line);
        bool sets = t.length == 6 && same(t.at[0].text, slot->name) && same(t.at[1].text, "[") && t.at[2].kind == STRING && same(t.at[4].text, "is");
        if (sets) push(&facts, (void *)t.at[2].text), push(&facts, (void *)t.at[5].text);
    }
    return facts;
}
static bool flag_says(const Entry *entry, const char *fact) {
    return is(entry, "flag") && entry->define && mentioned(&entry->define->code->below, fact);
}
static const char *title_said(const List *facts) {
    for (size_t f = 0; f + 1 < facts->length; f += 2)
        if (same(facts->at[f], "title of")) return facts->at[f + 1];
    return NULL;
}
void known_as(Loading *loading, Entry *entry) {
    Declared *known = take(sizeof *known);
    const char *first = is(entry, "language") ? NULL : first_words(&entry->words);
    *known = (Declared){.kind = entry->kind, .name = entry->name, .home = entry->home, .starts = first ? first : entry->name, .reads_lines = entry->lines,
                        .words = entry->words, .facts = facts_of(entry), .title = entry->title, .says_literal = flag_says(entry, "\"literal\"")};
    memcpy(known->names, entry->arguments, sizeof known->names);
    push(&loading->program->declared, known);
    push(&loading->entries, entry);
}

static void declare(Loading *loading, Line *line, const char *kind, const char *name) {
    Entry *entry = take(sizeof *entry);
    entry->kind = same(kind, "statement") ? kind_of_statement(line) : kind;
    entry->name = name;
    entry->home = line->source;
    written_with(entry, line, name); /* the name is how it is written, unless `words` says */

    if (is(entry, "mistake")) {
        List ways = {0};
        each(Line, under, &line->below) read_mistake_line(entry, under, &ways);
        add_mistakes(loading->program, entry, line, ways);
    } else each(Line, under, &line->below) read_entry_line(loading, entry, under);

    const List facts = facts_of(entry);
    entry->title = title_said(&facts);
    if (entry->title && !is_title(name)) fail(line, "a title is one word with a capital, and a colon");
    entry->says_sign = flag_says(entry, "\"signs\"");
    entry->writes = is(entry, "statement") && entry->line->name && (!only_facts(entry->line) || mentioned(&entry->line->code->below, "\"instead\""));
    loading->writers += entry->writes;
    known_as(loading, entry);
}
bool declares(Loading *loading, Line *line) {
    static const char *kinds[] = {"language", "statement", "mistake"};
    const char *name;
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++) {
        if (!starts(line->text, kinds[k], &name)) continue;
        declare(loading, line, kinds[k], name);
        return true;
    }
    return false;
}

/* ---- which entry a line is of */
Entry *language_of(Loading *loading, const Line *line, const char *text, const char **rest) {
    Entry *found = NULL;
    size_t longest = 0;
    each(Entry, entry, &loading->entries) {
        if (!is(entry, "language")) continue;
        size_t length = strlen(entry->name);
        if ((found && length <= longest) || strncmp(text, entry->name, length)) continue;
        const char *after = text + length;
        if ((*after != ' ' && *after != '[') || !reaches(entry, line)) continue;
        found = entry, longest = length, *rest = after + strspn(after, " ");
    }
    return found;
}
Entry *entry_named(Loading *loading, const char *kind, const char *name) {
    each(Entry, entry, &loading->entries) if (is(entry, kind) && same(entry->name, name)) return entry;
    return NULL;
}

enum { MOST_TAKEN = sizeof ((Hook *)0)->args / sizeof *((Hook *)0)->args };
static const char *words_from(const Line *line, const Tokens *tokens, int from, int to) {
    Text all = {0};
    for (int t = from; t < to; t++) { /* a text keeps its quotes */
        const Token one = tokens->at[t];
        add(&all, "%s%s", t > from ? " " : "", one.kind == STRING ? copy(line->text + one.at, one.length) : one.text);
    }
    return all.at;
}
/* whether the tokens are the PATTERN, and what each of its names in capitals takes: the words up to the next word of the pattern */
static bool written_as(const Tokens *pattern, const Line *line, const Tokens *tokens, const char **took) {
    int t = 0, names = 0, from[MOST_TAKEN], to[MOST_TAKEN];
    for (int p = 0; p < pattern->length; p++) {
        if (t >= tokens->length) return false;
        if (!is_named(pattern->at[p])) {
            if (!same(tokens->at[t++].text, pattern->at[p].text)) return false;
            continue;
        }
        const Token *until = p + 1 < pattern->length ? &pattern->at[p + 1] : NULL;
        from[names] = t++;
        while (t < tokens->length && (!until || (!is_named(*until) && !same(tokens->at[t].text, until->text)))) t++;
        to[names++] = t;
    }
    if (t != tokens->length) return false;
    for (int n = 0; n < names; n++) took[n] = words_from(line, tokens, from[n], to[n]);
    return true;
}
static int words_of_its_own(const Entry *entry) {
    int own = 0;
    for (int t = 0; t < entry->words.length; t++) own += !is_named(entry->words.at[t]);
    return own;
}
Entry *written_by(Loading *loading, const Line *from, const char *kind, Line *line, Hook *hook) {
    const Tokens tokens = tokens_of(line, line->text);
    bool starts_with_sign = !isalnum((unsigned char)*line->text) && !strchr("_(\"", *line->text); /* `REST is positive` is a question */
    Entry *found = NULL;
    int most = -1;
    memset(hook->args, 0, sizeof hook->args);
    each(Entry, entry, &loading->entries) {
        const char *took[MOST_TAKEN] = {0};
        if (!is(entry, kind) || !entry->words.length || !reaches(entry, from) || !written_as(&entry->words, line, &tokens, took)) continue;
        if (entry->says_sign && !starts_with_sign) continue;
        int own = words_of_its_own(entry); /* `NAMES is changed` before `SIGN is NAME` */
        if (own <= most) continue;
        found = entry, most = own;
        memcpy(hook->args, took, sizeof took);
    }
    return found;
}
