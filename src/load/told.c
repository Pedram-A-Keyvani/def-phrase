/* Hooks in def-phrase. `hook define WORD` calls the table of the word being made WORD, `hook line LINE` that of a statement's
 * line, and the names in capitals of the entry are what they took. Lines that only say facts the kernel does itself, so that the
 * words a library is written with can be declared so. Any others run while compiling, in a file that uses the kernel. What a hook
 * adds to `["instead"]` are lines, read in the place of its own. */
#include <string.h>
#include "told.h"
#include "entries.h"
#include "facts.h"
#include "self.h"
#include "slots.h"
#include "texts.h"
#define MOST_WRITTEN 1000 /* lines written for lines that were written: more say themselves again */

/* ---- lines that were written */
/* they are read as if in the place of the line they are for, and see the words of the hook's file too */
static void placed_at(List *lines, Source *source, int number, Source *words_of) {
    each(Line, line, lines) {
        line->source = source, line->number = number;
        line->words_of = line->also = words_of;
        placed_at(&line->below, source, number, words_of);
    }
}
static List lines_written(const List *texts, const Line *instead_of, Source *words_of) {
    Text text = {0};
    add(&text, "%s", "");
    each(const char, one, texts) add(&text, "%s\n", one);
    List lines = read_text(instead_of->file, text.at);
    placed_at(&lines, instead_of->source, instead_of->number, words_of);
    return lines;
}
static void replace_line(Loading *loading, const Slot *slot, Hook *hook) {
    hook->replace = lines_written(&hook->instead, hook->line, slot->code->source);
    if (!hook->replace.length) fail(hook->line, "the hook of `%s` wrote no lines", hook->line->text);
    if (hook->line->within) set_within(&hook->replace, hook->line->within);
    if (loading->written++ > MOST_WRITTEN) fail(hook->line, "`%s` writes lines that say it again, without end", hook->line->text);
}
void write_body(Word *word, const Entry *language) {
    List lines = lines_written(&word->said, word->line, language->home);
    if (!lines.length) fail(word->line, "the language `%s` wrote no lines for this body", language->name);
    if (word->within) set_within(&lines, word);
    word->line->below = lines;
}
void write_out(Loading *loading, List *lines, const Line *header) {
    if (!loading->writers) return;
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        if (!line->also) line->also = header->also;
        if (!line->words_of) line->words_of = header->words_of;
        Hook hook = {.program = loading->program, .line = line, .before = loading->last};
        const Entry *statement = written_by(loading, line, "statement", line, &hook);
        bool writes = statement && statement->writes;
        if (writes) run_slot(loading, statement->line, &hook);
        if (writes && !hook.declined) *lines = spliced(*lines, i--, hook.replace); /* and what it wrote is read next */
        else write_out(loading, &line->below, line);
    }
}

/* ---- running one */
/* LINE of a hook with NAME written as VALUE, what it took. The text `"NAME"` alone is asked of TABLE, as TABLE["took"]["NAME"]: the
 * lines are then the same for each line they run for, so they are built once, and what was taken may have quotes in it. */
static Line *with_taken(const Line *line, const char *name, const char *value, const char *table) {
    Text text = {0};
    add(&text, "%s", "");
    for (const char *s = line->text, *end; *s; s = end) { /* a text, or what is between two */
        bool quoted = *s == '"';
        end = s + 1 + strcspn(s + 1, "\"");
        if (quoted && *end) end++;
        const char *part = copy(s, end - s);
        if (quoted && same(part, form("\"%s\"", name))) { add(&text, "%s[\"took\"][\"%s\"]", table, name); continue; }
        const char *filled = replaced(part, name, value);
        if (quoted && strchr(value, '"') && !same(part, filled))
            fail(line, "what `%s` took has a text in it, `%s`, so it is a text of its own here: `\"%s\"`, joined to the rest", name, value, name);
        add(&text, "%s", filled);
    }
    Line *made = take(sizeof *made);
    *made = *line, made->text = text.at, made->below = (List){0};
    each(Line, under, &line->below) push(&made->below, with_taken(under, name, value, table));
    return made;
}
/* the lines of the hook, about the table of what is being made */
static List lines_to_run(const Slot *slot, const Hook *hook) {
    const char *table = form("%s[\"definition\"]", slot->code->source->kernel);
    List lines = {0};
    each(Line, written, &slot->code->below) {
        const Line *line = written;
        for (int n = 0; n < 8; n++)
            if (slot->arguments[n] && hook->args[n]) line = with_taken(line, slot->arguments[n], hook->args[n], table);
        push(&lines, hook_substitute(line, 0, slot->name, table));
    }
    return lines;
}
static void run_while_compiling(Loading *loading, const Slot *slot, Hook *hook) {
    if (!slot->code->source->kernel) fail(slot->code, "a hook that does more than set facts runs while compiling: its file needs the resource `kernel`");
    Word *word = hook->word;
    if (!word) word = take(sizeof *word), word->language = "", word->reads = BODY_NONE; /* a statement's line is told as a word with no phrase */
    Line *before = word->line;
    if (!before) word->line = hook->line;
    loading->hook = hook, loading->took = slot->arguments;
    run_self(loading, hook->line, lines_to_run(slot, hook), word);
    loading->hook = NULL, word->line = before;
    if (!hook->word && word->declined) { hook->declined = true; return; }
    each(char, line, &word->instead) push(&hook->instead, line);
    if (!hook->word && !hook->instead.length) fail(hook->line, "the hook of `%s` wrote no lines: it adds them to `%s[\"instead\"]`", hook->line->text, slot->name);
}
/* false when a line does more than say a fact: then none is done */
static bool do_facts(const Slot *slot, Hook *hook) {
    Said said;
    each(Line, line, &slot->code->below) if (!fact_said(line, slot, hook->args, &said)) return false;
    each(Line, line, &slot->code->below) fact_said(line, slot, hook->args, &said), do_fact(hook, &said);
    return true;
}
void run_told(Loading *loading, const Slot *slot, Hook *hook) {
    if (!do_facts(slot, hook)) run_while_compiling(loading, slot, hook);
    if (hook->instead.length && !hook->declined) replace_line(loading, slot, hook);
}
