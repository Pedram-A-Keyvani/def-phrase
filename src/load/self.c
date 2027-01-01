/* `self`: the language as the kernel has it, as tables that lines run while compiling can read and change. They are given to those
 * lines as records, and taken back as records. A record is a line, `DEPTH KEY KIND VALUE` with tabs between: KIND is `t` for a
 * table, `l` for a list, whose items are the records a step deeper, `s` for a text and `b` for yes or no.
 *
 *     words            each phrase there is, with what is known of it
 *     languages, statements, flags       each entry, by its name
 *     last word        the one defined last
 *     definition       the word being made, or a statement's line: what a hook sets here is done to it
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "self.h"
#include "entries.h"
#include "facts.h"
#include "languages.h"
#include "phrases.h"
#include "texts.h"

static const struct { const char *section, *kind; } entry_sections[] = {{"languages", "language"}, {"statements", "statement"}, {"flags", "flag"}};
enum { ENTRY_SECTIONS = sizeof entry_sections / sizeof *entry_sections };

/* ---- written as records */
static void add_table(Text *out, int depth, const char *key) { add(out, "%d\t%s\tt\t\n", depth, key); }
static void add_list(Text *out, int depth, const char *key) { add(out, "%d\t%s\tl\t\n", depth, key); }
static void add_text(Text *out, int depth, const char *key, const char *value) { add(out, "%d\t%s\ts\t%s\n", depth, key, escaped(value)); }
static void add_truth(Text *out, int depth, const char *key, bool value) { add(out, "%d\t%s\tb\t%d\n", depth, key, value); }
static void add_item(Text *out, int depth, const char *value) { add_text(out, depth, "", value); }

static void add_names(Text *out, int depth, const Word *word) {
    const char *name = word->naming ? word->names[word->naming - 1] : word->has_its_name;
    add_text(out, depth, "has its name", name ? name : "");
    add_text(out, depth, "language", word->language ? word->language : ""); /* not known while its flags run */
}
/* one of the words there are, as a line of SOURCE has it */
static void add_word(Text *out, int depth, const Source *source, const Word *word) {
    const Line here = {.source = (Source *)source};
    const char *clash;
    const Word as = as_seen(source, word, &clash);
    add_names(out, depth, &as);
    add_truth(out, depth, "is seen", sees(&here, word));
    add_truth(out, depth, "is here", word->line && word->line->source == source);
    each(const FactKept, kept, &word->facts) /* what flags of a library say of it, for that library */
        if (fact_in(&word->facts, kept->name) == kept->value) add_text(out, depth, escaped(kept->name), kept->value);
}
/* the word being made: what a hook may set, and what one that writes lines asks for */
static void add_definition(Text *out, const Source *source, const Word *original) {
    const char *clash;
    const Word as = as_seen(source, original, &clash), *word = &as;
    add_table(out, 0, "definition");
    add_names(out, 1, word);
    add_text(out, 1, "reads", word->reads == BODY_NONE ? "nothing" : word->reader ? word->reader : "");
    add_list(out, 1, "literal");
    each(const char, name, &word->literal) add_item(out, 2, name);
    if (!word->line) return;
    add_text(out, 1, "text", lines_text(&word->line->below)); /* what is under it, as written */
    add_list(out, 1, "places");
    for (int n = 0; n < word->takes; n++) add_item(out, 2, word->names[n]);
    add_list(out, 1, "lines");
    add_list(out, 1, "instead");
}
/* what a hook took, and the phrase of a word that is only being made */
static void add_hook(Text *out, const Hook *hook, const char *const *took) {
    add_text(out, 1, "phrase", hook->phrase ? hook->phrase : "");
    add_table(out, 1, "took");
    for (int n = 0; n < 8; n++) if (took[n] && hook->args[n]) add_text(out, 2, took[n], hook->args[n]);
}
const char *state_of(const Loading *loading, const Source *source, const Word *definition) {
    Text out = {0};
    add_table(&out, 0, "words");
    each(const Word, word, &loading->program->words) {
        each(const Tokens, phrase, &word->patterns) {
            add_table(&out, 1, escaped(phrase_of(word, phrase)));
            add_word(&out, 2, source, word);
        }
    }
    for (size_t s = 0; s < ENTRY_SECTIONS; s++) {
        add_table(&out, 0, entry_sections[s].section);
        each(const Entry, entry, &loading->entries)
            if (same(entry->kind, entry_sections[s].kind)) add(&out, "1\t%s\ts\t%s\n", entry->name, entry->name);
    }
    if (loading->last) add_table(&out, 0, "last word"), add_word(&out, 1, source, loading->last);
    if (definition) add_definition(&out, source, definition);
    if (definition && loading->hook) add_hook(&out, loading->hook, loading->took);
    return out.at;
}

/* ---- and taken back: the sections above change the language, and the rest is the file's own */
typedef struct { int depth; const char *key, *value; } Record;
typedef struct {
    Loading *loading;
    const Line *where;
    Word *definition;
    const char *section, *phrase, *fact; /* what the record is in: of `words`, the phrase; of `definition`, the fact its items are of */
    List phrases;                        /* of Spelled, once one is asked for */
    Text rest;                           /* the records of the other sections */
} Taking;

static bool record_of(const char *at, const char *end, Record *record) {
    char *text = copy(at, end - at), *key = strchr(text, '\t'), *kind = key ? strchr(key + 1, '\t') : NULL, *value = kind ? strchr(kind + 1, '\t') : NULL;
    if (!value) return false;
    *key = *kind = *value = 0;
    *record = (Record){atoi(text), key + 1, value + 1};
    return true;
}

typedef struct { const char *said; Word *word; } Spelled;
static List spelled(const Program *program) { /* every phrase there is, with its word */
    List all = {0};
    each(Word, word, &program->words) {
        each(const Tokens, phrase, &word->patterns) {
            Spelled *one = take(sizeof *one);
            *one = (Spelled){phrase_of(word, phrase), word};
            push(&all, one);
        }
    }
    return all;
}
/* the file changed which place of a word has its name: kept with the file, for its lines and its users' */
static void name_moved(Program *program, Source *file, Word *word, const char *place) {
    const char *clash;
    const Word as = as_seen(file, word, &clash);
    int said = place_called(word, place);
    if (said == fact_of(&as, FACT_HAS_ITS_NAME) && !clash) return;
    Change *made = take(sizeof *made);
    *made = (Change){word, FACT_HAS_ITS_NAME, said};
    push(&file->changes, made);
    program->version++;
}
static void take_of_word(Taking *taking, const Record *record, Word *word) {
    const char *key = record->key, *value = record->value;
    if (same(key, "has its name")) {
        if (*value && !place_called(word, value)) fail(taking->where, "`%s` has no place %s", taking->phrase, value);
        name_moved(taking->loading->program, taking->where->source, word, value);
        return;
    }
    if (same(key, "language") || same(key, "is seen") || same(key, "is here")) return;
    const char *kept = fact_in(&word->facts, key);
    if (!kept || !same(escaped(kept), value)) fail(taking->where, "of a word there is, only `has its name` can be changed, not `%s`", key);
}
static void take_word(Taking *taking, const Record *record) {
    if (record->depth == 1) taking->phrase = record->key;
    if (record->depth != 2) return;
    if (!taking->phrases.length) taking->phrases = spelled(taking->loading->program);
    bool found = false;
    each(const Spelled, one, &taking->phrases) if (same(one->said, taking->phrase)) take_of_word(taking, record, one->word), found = true;
    if (!found) fail(taking->where, "there is no word `%s`", taking->phrase);
}
static void take_definition(Taking *taking, const Record *record) {
    if (!taking->definition) return;
    if (record->depth == 1) set_fact(taking->definition, taking->fact = record->key, record->value);
    if (record->depth == 2) add_to_fact(taking->definition, taking->fact, record->value);
}
/* a name that no entry of KIND has is another name for the one that is its value */
static void take_entry(Taking *taking, const Record *record, const char *kind) {
    Loading *loading = taking->loading;
    const Line *where = taking->where;
    if (record->depth != 1 || entry_named(loading, kind, record->key)) return;
    const Entry *old = entry_named(loading, kind, record->value);
    if (!old) fail(where, "there is no %s `%s`", kind, record->value);
    Entry *entry = take(sizeof *entry);
    *entry = *old;
    entry->name = record->key;
    entry->home = where->source; /* the new name reaches as far as what this file defines */
    if (!same(kind, "language")) entry->words = tokens_of(where, record->key); /* its names in capitals, in the same order */
    known_as(loading, entry);
}
static const char *entries_in(const char *section) { /* their kind; NULL for a section of none */
    for (size_t s = 0; s < ENTRY_SECTIONS; s++)
        if (same(entry_sections[s].section, section)) return entry_sections[s].kind;
    return NULL;
}
static bool take_record(Taking *taking, const Record *record) { /* false for what is the file's own */
    if (!record->depth) taking->section = record->key;
    const char *section = taking->section, *kind = entries_in(section);
    if (kind) take_entry(taking, record, kind);
    else if (same(section, "words")) take_word(taking, record);
    else if (same(section, "definition")) take_definition(taking, record);
    else return same(section, "last word");
    return true;
}
/* whether STATE goes on with the record from AT to END; it is then after it, and NULL from the first that differs */
static bool goes_on(const char **state, const char *at, const char *end) {
    size_t length = end + 1 - at;
    bool so = *state && !strncmp(*state, at, length);
    *state = so ? *state + length : NULL;
    return so;
}
/* TOLD is STATE and GIVEN, as the lines left them */
static void take_back(Taking *taking, const char *told, const char *state, const char *given) {
    for (const char *at = told, *end; (end = strchr(at, '\n')); at = end + 1) {
        bool as_it_was = goes_on(&state, at, end);
        if (as_it_was && *at == '2' && same(taking->section, "words")) continue; /* most are: nothing new of a word there is */
        Record record;
        if (!record_of(at, end, &record)) continue;
        if (!take_record(taking, &record)) add(&taking->rest, "%.*s\n", (int)(end - at), at);
    }
    self_wrote(taking->where->source, given, taking->rest.at);
}

/* ---- running lines */
/* The lines that the files HOME uses put around what runs while compiling, with HOME's name for the kernel: how `self` is filled
 * and given back is theirs to say, in their own words. */
static void add_wraps(List *out, const List *wraps, const char *kernel) {
    each(const Wrap, wrap, wraps) each(const Line, line, &wrap->line->below) push(out, hook_substitute(line, 0, wrap->name, kernel));
}
static _Noreturn void no_wraps(const Line *where, const Source *home, const char *when, const char *fact) {
    fail(where, "%s runs lines while compiling, but the kernel file it uses does not say what runs %s them: a statement there sets `LINE[\"%s\"]`", last_name(home->path), when, fact);
}
void wrap_first(List *out, const Line *where, const Source *home) {
    size_t before = out->length;
    each(const Source, used, &home->uses) add_wraps(out, &used->runs_first, home->kernel);
    if (out->length == before) no_wraps(where, home, "before", "runs first");
}
void wrap_last(List *out, const Line *where, const Source *home) {
    size_t before = out->length;
    each(const Source, used, &home->uses) add_wraps(out, &used->runs_last, home->kernel);
    if (out->length == before) no_wraps(where, home, "after", "runs last");
}
void run_self(Loading *loading, const Line *where, List lines, Word *definition) {
    Program *program = loading->program;
    const Source *home = ((const Line *)lines.at[0])->source; /* a modifier's lines are its own file's, run for the file it is written in */
    lines_reader(loading, where->source);
    const char *given = self_view(program, where, &lines, where->source, home);
    wrap_last(&lines, where, home);
    const char *state = state_of(loading, where->source, definition);
    fputs(compile_time(program, where, lines, form("%s%s", state, given)), stderr); /* what the lines said, while compiling */

    Taking taking = {.loading = loading, .where = where, .definition = definition, .section = "", .phrase = "", .fact = ""};
    add(&taking.rest, "%s", "");
    take_back(&taking, program->told, state, given);
}
