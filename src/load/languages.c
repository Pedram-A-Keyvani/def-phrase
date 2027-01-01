/* Which language reads what: a word's body, a file's own lines, a command. */
#include <string.h>
#include "languages.h"
#include "entries.h"
#include "files.h"
#include "resources.h"
#include "slots.h"
#include "texts.h"

/* ---- a file's own lines */
Entry *reader_of(Loading *loading, const Source *file) {
    const Line at = {.source = (Source *)file};
    Entry *found = NULL;
    each(Entry, entry, &loading->entries) {
        if (!entry->lines || !reaches(entry, &at)) continue;
        if (found && found->lines != entry->lines) fail(NULL, "two languages read the lines of %s: `%s` and `%s`", file->path, found->name, entry->name);
        found = entry;
    }
    return found;
}
void lines_reader(Loading *loading, const Source *file) {
    Program *program = loading->program;
    const Entry *found = reader_of(loading, file);
    if (!found && program->main.length) { /* a library's `shared NAME is 0` is among them: with no language here, its own reads it */
        bool own = false;
        each(const Line, line, &program->main) own |= line->source == file;
        if (!own) found = reader_of(loading, ((const Line *)program->main.at[0])->source);
    }
    program->read_lines = found ? function_of(loading, found->lines) : NULL;
    program->done_lines = found ? function_of(loading, found->done) : NULL;
    program->language = found ? found->name : NULL;
}
_Noreturn void no_reader(const Line *line) {
    const Program *all = load_all();
    each(const Declared, known, &all->declared) {
        if (!known->reads_lines) continue;
        const char *needed = form("the resource `%s`", use_file(line->file, known->home->path)), *more = more_uses(line->file, line->number, needed);
        fail(line, "cannot read this sentence without %s, whose language `%s` reads a program's lines%s%s", needed, known->name, *more ? "; the file also needs " : "", more);
    }
    fail(line, "no language reads these lines: no library has one with `hook lines`");
}
void lay_out(Page *page) {
    Loading *loading = page->loading;
    for (size_t e = 0; page->lines.length && e < loading->entries.length; e++) { /* what runs may declare more */
        const Entry *entry = loading->entries.at[e];
        if (!entry->page || !uses(page->source, entry->home)) continue;
        Hook hook = {.program = loading->program, .line = page->lines.at[0], .lines = &page->lines, .in_program = page->is_program};
        run_slot(loading, entry->page, &hook);
    }
}

/* ---- a word's body */
/* the language that `reads` names, one that the file of LANGUAGE sees */
static Entry *named_reader(Loading *loading, const Word *word, const Entry *language) {
    const Line *line = word->line, from = {.source = language->home};
    Entry *found = NULL;
    const Entry *unseen = NULL;
    each(Entry, entry, &loading->entries) {
        if (!entry->read || !same(entry->kind, "language") || !same(entry->name, word->reader)) continue;
        if (reaches(entry, &from)) found = entry;
        else unseen = entry;
    }
    if (found) return found;
    if (!unseen) fail(line, "there is no language `%s` that reads a body: one with `hook read`", word->reader);
    const char *home = language->home->path, *needed = use_file(home, unseen->home->path);
    if (language->home == line->source) fail(line, "this file does not see the language `%s` that reads the body: it needs the resource `%s`", word->reader, needed);
    fail(line, "%s, where `%s` is written, does not see the language `%s` that reads the body: it needs the resource `%s`", last_name(home), language->name, word->reader, needed);
}
Entry *reader_of_body(Loading *loading, const Word *word, Entry *language) {
    Entry *reader = word->reader ? named_reader(loading, word, language)
                  : language->read ? language
                  : reader_of(loading, word->line->source);
    if (!reader || !reader->read) fail(word->line, "no language reads the body of this word: name one with `reads`");
    return reader;
}

/* ---- commands */
/* `hook command NAME TAKES from FILE` */
static Command *told_command(Line *line) {
    Command *command = take(sizeof *command);
    const char *said = line->text + strlen("hook command "), *at = said + strspn(said, " "), *end = strstr(line->text, " from "), *from = end + strlen(" from ");
    while (at < end) {
        size_t length = strcspn(at, " ");
        const char *word = copy(at, length);
        if (!command->name) command->name = word;
        else push(&command->takes, (void *)word);
        at += length + strspn(at + length, " ");
    }
    const List files = files_named(line, from);
    if (files.length != 1) fail(line, "a command is told in the words of one file: `%s` is %zu", from, files.length);
    command->file = files.at[0], command->line = line;
    return command;
}
static void add_commands(Loading *loading, const Entry *language) {
    Program *program = loading->program;
    each(Line, line, &language->told) push(&program->told_commands, told_command(line));
    if (language->command) push(&program->commands, (void *)function_of(loading, language->command));
}
void commands_of(Loading *loading) {
    const Line at = {.source = loading->program->top};
    const Entry *own = reader_of(loading, at.source);
    if (own) add_commands(loading, own);
    each(const Entry, entry, &loading->entries) if (entry != own && reaches(entry, &at)) add_commands(loading, entry);
}
