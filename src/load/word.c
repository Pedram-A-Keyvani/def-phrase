/* A word.
 *
 *     def NUMBER doubled            its first line: a language, and a phrase; more phrases may follow, a line each
 *             NUMBER > 0            what is said of it: flags, and what whoever uses it shows
 *         NUMBER * 2                its body
 *
 * `read_word` tells how one is read. A word defined earlier is looser: a line is split by it first. */
#include <string.h>
#include "word.h"
#include "entries.h"
#include "languages.h"
#include "parts.h"
#include "phrases.h"
#include "places.h"
#include "resources.h"
#include "self.h"
#include "slots.h"
#include "texts.h"
#include "told.h"

bool bodies_to_write;
typedef struct { Word *word; Entry *language; Word *before; } Unwritten; /* BEFORE: the word defined before it */

static Line *line_read(const Page *page) { return page->lines.at[page->at]; }

/* ---- its first line */
/* A def-phrase word `def W... A0`, with `A0 is taken as written`, that speaks of `self` is a modifier: in front of a definition, it
 * runs while compiling, with A0 the table of what is being made. */
static bool starts_with_phrase(const char *text, const Tokens *phrase, const char **rest) {
    const int last = phrase->length - 1;
    if (last < 1 || !same(phrase->at[last].text, "A0")) return false;
    for (int p = 0; p < last; p++) if (!starts(text, phrase->at[p].text, &text)) return false;
    *rest = text;
    return true;
}
static Word *modifier_of(const Program *program, const Line *line, const char *text, const char **rest) {
    each(Word, word, &program->words) {
        bool can_be = word->does == TREE && word->takes == 1 && word->written == 1;
        if (can_be && starts_with_phrase(text, word->patterns.at[0], rest) && sees(line, word)) return word;
    }
    return NULL;
}
bool begins_word(Loading *loading, const Line *line) {
    const char *text = line->text, *rest;
    while (modifier_of(loading->program, line, text, &rest)) text = rest;
    return language_of(loading, line, text, &rest);
}
Header header_of(Page *page, const Line *line) {
    Loading *loading = page->loading;
    Header header = {.text = line->text};
    const char *rest, *after;
    for (Word *modifier; (modifier = modifier_of(loading->program, line, header.text, &rest)) && language_of(loading, line, rest, &after); header.text = rest)
        push(&header.modifiers, modifier);
    header.language = language_of(loading, line, header.text, &header.phrase);
    const Entry *unseen = header.language ? NULL : language_of(loading, NULL, line->text, &after); /* one that this file does not use */
    if (unseen && !reaches(unseen, line)) fail_unused(line, unseen);
    return header;
}
/* `def [flags] PHRASE`, as it was written before what is said of a word had lines of its own */
static _Noreturn void said_in_brackets(const Line *line, const Header *header) {
    const char *said = header->phrase + 1, *phrase = said + strcspn(said, "]");
    if (*phrase) phrase++;
    phrase += strspn(phrase, " ");
    fail(line, "what is said of a word goes right under it, further in than its body: `%.*s %s`, and `%.*s` on the next line",
         (int)(header->phrase - header->text), header->text, phrase, (int)strcspn(said, ",]"), said);
}

/* ---- a body that is not there */
/* With only a comment under it, its body is still to write, as the comment says: a language's command reads the program without it. */
static void no_body(const Word *word) {
    const Line *line = word->line;
    bool planned = comment_under(line->file, line->number);
    if (planned && bodies_to_write) return;
    if (planned) fail(line, "`%s` has only a comment under it: its lines are still to write, under the comment that says what they do", line->text);
    fail(line, "`%s` has no lines under it: its body is indented below it (words in a row share the body of the last)", line->text);
}
void none_open(Page *page) {
    if (page->open) no_body(page->open);
    page->open = NULL;
}

/* ---- what is said of it */
/* the line that the body of the word being read is under: words in a row share it */
static size_t body_line(const Page *page, const Word *word) {
    size_t under = page->at;
    if (word->reads == BODY_NONE) return under;
    while (!((Line *)page->lines.at[under])->below.length && under + 1 < page->lines.length && begins_word(page->loading, page->lines.at[under + 1])) under++;
    return under;
}
/* what is said of the word, a flag after another; true when one put other lines in the place of its line */
static bool flags_replace(Page *page, Hook *hook, const List *flags, size_t under) {
    Loading *loading = page->loading;
    Line *line = line_read(page);
    each(Line, said, flags) {
        Entry *flag = written_by(loading, said, "flag", said, hook);
        hook->line = page->at == under ? without_flag(line, said) : line; /* a flag may repeat or change the rest of it */
        run_slot(loading, flag->define, hook);
        run_slot(loading, flag->does, hook);
        hook->line = line;
        memset(hook->args, 0, sizeof hook->args);
        if (!hook->replace.length) continue;
        if (page->at != under) fail(said, "`%s` makes other words of this one, so the body goes right under `%s`, and no other word shares it", said->text, line->text);
        in_place_of(page, hook->replace, flag->home);
        return true;
    }
    return false;
}
static void run_modifiers(Page *page, const Header *header, Word *word) {
    each(Word, modifier, &header->modifiers) {
        const char *table = form("%s[\"definition\"]", modifier->line->source->kernel);
        List lines = {0};
        each(Line, line, &modifier->line->below) push(&lines, hook_substitute(line, 0, modifier->names[0], table));
        run_self(page->loading, line_read(page), lines, word);
    }
}

/* ---- its body */
/* The words written in the body are taken out of it: they are words of the file that its lines alone see. */
static List nested_out(Word *word, List *body) {
    List nested = {0}, rest = {0};
    each(Line, line, body) push(line->nested ? &nested : &rest, line);
    *body = rest;
    return word->inside = nested;
}
/* the line at UNDER with only the body's lines under it, and the words written among them after it, as words of their own */
static void own_body(Page *page, Word *word, const Parts *parts, const Entry *language, size_t under) {
    Line *own = take(sizeof *own);
    *own = *(Line *)page->lines.at[under], own->below = parts->body, own->about = 0;
    word->within = own->within, page->loading->written = 0;
    bool sentences = word->reads == BODY_WORDS && !language->body; /* not C, or what the language makes other lines of */
    if (sentences) write_out(page->loading, &own->below, own);

    const List nested = nested_out(word, &own->below);
    if (nested.length && !own->below.length) fail(own, "`%s` has only words in its body, and no sentence that says what it does", own->text);
    if (nested.length || word->within) {
        each(Titled, title, &parts->titled) set_within(&title->lines, word);
        set_within(&word->needs, word), set_within(&own->below, word), set_within(&nested, word);
    }
    List lines = {0};
    push(&lines, own);
    each(Line, line, &nested) push(&lines, line);
    page->lines = spliced(page->lines, under, lines);
}

const char *kind_named(const char *name) {
    static const char *kinds[] = {"value", "int", "float", "text", "list", "table", "range", "stream", "bool", "nothing", "list of int", "list of float", "list of text", "list of bool"};
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++) if (same(name, kinds[k])) return kinds[k];
    return NULL;
}
Version *version_added(Word *word, Line *line) {
    Version *version = take(sizeof *version);
    version->line = line;
    push(&word->versions, version);
    return version;
}
/* the C of a word that says what it answers gives that: a number, or a yes or a no */
static void answers_checked(const Word *word) {
    bool number = word->as_c && strchr("+-*/%", *word->as_c);
    each(const Version, version, &word->versions) {
        const Kinds kinds = version->gives ? BASE(gives(version)) : 0;
        if (kinds && !(kinds & ~(number ? INT | FLOAT : BOOL))) continue;
        fail(word->answered, "what the word answers is %s, and its C at line %d gives %s", number ? "a number" : "a yes or a no, a `bool`", version->line->number, version->gives ? version->gives : "nothing");
    }
}
/* what the C of each version says of the word, once its language has read them */
static void versions_known(Word *word) {
    word->adds = word->as_c && strchr("+-", *word->as_c) ? *word->as_c : 0;
    if (!word->versions.length) fail(word->line, "the language `%s` read no C in this body", word->reader ? word->reader : word->language);
    if (word->answered) answers_checked(word);
    kinds_known(word);
    cut_apart(word);
}
/* The language `reads` names reads the body; else its own; else the one that reads the file's lines. C is read at once, and lines when
 * they are needed. */
static void body_read(Loading *loading, Word *word, Entry *language) {
    bool lines = word->reads == BODY_WORDS, c = word->reads == BODY_VERSIONS && !word->versions.length;
    if (!lines && !c) return;
    Entry *reader = reader_of_body(loading, word, language);
    if (lines) {
        word->read = function_of(loading, reader->read);
        word->done = function_of(loading, language->done ? language->done : reader->done);
    } else {
        Hook hook = {.program = loading->program, .word = word, .line = word->line, .lines = &word->line->below};
        run_slot(loading, reader->read, &hook);
    }
}

/* ---- the whole of it */
/* what is left of a word once its phrases are known */
static void finish(Loading *loading, Word *word, Entry *language, Hook *hook) {
    if (word->reads != BODY_NONE) {
        places_used(loading, word);
        run_slot(loading, language->body, hook);
    }
    if (word->translated) write_body(word, language);
    if (word->does == CCODE) places_apart_in_c(word);
    body_read(loading, word, language);
    if (word->reads == BODY_VERSIONS) versions_known(word);
    word->unwritten = false;
}
/* What def-phrase writes a body may ask for every word of the file: it runs when they are all known. */
static void finish_later(Page *page, Word *word, Entry *language) {
    Unwritten *later = take(sizeof *later);
    *later = (Unwritten){word, language, page->loading->last};
    push(&page->unwritten, later);
    word->unwritten = true;
}
void finish_unwritten(Page *page) { /* each with the words before it as they were */
    Loading *loading = page->loading;
    Word *last = loading->last;
    each(Unwritten, one, &page->unwritten) {
        Hook hook = {.program = loading->program, .line = one->word->line, .word = one->word, .before = one->before, .in_program = page->is_program};
        loading->last = one->before;
        finish(loading, one->word, one->language, &hook);
    }
    loading->last = last;
}
static void add_word(Loading *loading, Word *word) {
    Program *program = loading->program;
    word->number = program->words.length;
    push(&program->words, word);
    program->version++;
    loading->last = word;
}
/* The word whose first phrase the line has. NULL when there is none to go on with: other lines took its place, or its body is still
 * to write. */
static Word *new_word(Page *page, const Header *header, Hook *hook) {
    Loading *loading = page->loading;
    const Entry *language = header->language;
    Word *word = hook->word = take(sizeof *word);
    hook->phrase = header->phrase;
    run_slot(loading, language->define, hook);
    run_slot(loading, language->does, hook);
    if (word->in_c && word->reads == BODY_WORDS) word->does = CCODE, word->reads = BODY_VERSIONS;

    bool has_body = word->reads != BODY_NONE;
    size_t under = body_line(page, word);
    const Line *last = page->lines.at[under];
    const Parts parts = parts_of(loading, last, has_body ? HAS_BODY : HAS_NO_BODY);
    memset(hook->args, 0, sizeof hook->args);
    if (has_body && last->below.length && !parts.body.length) { /* only a comment is under what is said of it */
        if (!bodies_to_write) fail(last, "the body of `%s` is only a comment: its lines are still to write, under the comment that says what they do", last->text);
        page->next = under + 1;
        return NULL;
    }
    if (flags_replace(page, hook, &parts.flags, under)) return NULL;
    word->flags = parts.flags, word->needs = parts.needs, word->titled = parts.titled, word->language = language->name;
    const List *proofs = titled(word, PROOFS);
    if (proofs) word->proofs = *proofs;
    own_body(page, word, &parts, language, under);
    run_modifiers(page, header, word);
    return word;
}
/* the word that waits for its body, when the line is one more phrase of it */
static Word *open_word(Page *page, const Header *header, const Line *line) {
    if (page->open && comment_under(page->open->line->file, page->open->line->number)) none_open(page); /* a comment under it is its body, still to write */
    if (page->open && page->open_language != header->language) fail(line, "these phrases cannot share a body");
    return page->open;
}
void read_word(Page *page, const Header *header) {
    Loading *loading = page->loading;
    Entry *language = header->language;
    Hook hook = {.program = loading->program, .line = line_read(page), .phrase = header->phrase, .before = loading->last, .in_program = page->is_program};
    if (*header->phrase == '[') said_in_brackets(hook.line, header);

    Word *word = open_word(page, header, hook.line);
    if (!word) word = new_word(page, header, &hook);
    if (!word) return;

    Line *line = word->line = line_read(page); /* a new word may have put its own in its place */
    add_phrase(word, line, hook.phrase);
    bool has_body = word->reads != BODY_NONE, waits = has_body && !line->below.length;
    page->open = waits ? word : NULL, page->open_language = language;
    if (waits) return;
    if (!has_body && line->below.length) fail(line, "a word of the kernel has no body");

    add_places_around(loading, word, language);
    hook.word = word, hook.line = line, hook.before = loading->last;
    bool told = has_body && language->body && language->body->name;
    if (told) finish_later(page, word, language);
    else finish(loading, word, language, &hook);
    add_word(loading, word);
}

/* ---- a line over a body that is a flag, and a question of a word there is too, says two things: neither is chosen */
static bool said_as(const Tokens *phrase, const Tokens *tokens) { /* each place takes one token */
    if (phrase->length != tokens->length) return false;
    for (int t = 0; t < tokens->length; t++) {
        const Token own = phrase->at[t], token = tokens->at[t];
        bool place = own.kind != STRING && is_slot(own.text, NULL);
        bool fits = place ? token.kind != WORD || is_argument(token) : same(own.text, token.text);
        if (!fits) return false;
    }
    return true;
}
static void means_one(const Program *program, const Word *word, const Line *flag) {
    const Tokens tokens = tokens_of(flag, flag->text);
    each(const Word, other, &program->words) {
        if (other == word || other->naming) continue;
        for (size_t k = 0; k < other->patterns.length; k++)
            if (said_as(other->patterns.at[k], &tokens) && sees(flag, other))
                fail(flag, "`%s` says two things here: it is a flag, and it asks `%s` of %s, line %d. Word that phrase another way", flag->text, phrase_text(other, k), other->line->file, other->line->number);
    }
}
void one_meaning(const Program *program) {
    each(const Word, word, &program->words) each(const Line, flag, &word->flags) means_one(program, word, flag);
}
