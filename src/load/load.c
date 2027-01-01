/* Loading: a program and the files it uses, read a line after another. The kernel knows `resources`, and the three words that declare
 * an entry (entries.c). Every other line is of a word (word.c), or a sentence, which an entry or the program's language reads.
 *
 *     load.c        this story
 *     resources.c   what a file uses, and so what its lines see; files.c, which files a name means
 *     entries.c     languages, statements and mistakes, and their hooks: slots.c, in C; told.c, in def-phrase
 *     word.c        a word; parts.c, what is under its first line; phrases.c, how it is said; places.c, what it takes
 *     facts.c       what hooks say of a word or a line
 *     languages.c   which language reads a body, a program's lines or a command
 *     self.c        the language as lines run while compiling have it
 *     texts.c       small steps on texts and lines
 */
#include <stdio.h>
#include <string.h>
#include "loading.h"
#include "entries.h"
#include "files.h"
#include "languages.h"
#include "phrases.h"
#include "resources.h"
#include "self.h"
#include "slots.h"
#include "texts.h"
#include "told.h"
#include "word.h"

/* ---- a line */
void in_place_of(Page *page, List lines, Source *home) {
    each(Line, line, &lines) line->also = home;
    page->lines = spliced(page->lines, page->at, lines);
    page->next = page->at;
}
static void run_waiting(Page *page) {
    const List waiting = page->waiting;
    page->waiting = (List){0};
    if (waiting.length) run_self(page->loading, waiting.at[0], waiting, NULL);
}
/* whether a statement of a library reads the line; any other is a sentence of the program */
static bool read_statement(Page *page, Line *line) {
    Loading *loading = page->loading;
    Hook hook = {.program = loading->program, .line = line, .before = loading->last, .in_program = page->is_program};
    Entry *statement = written_by(loading, line, "statement", line, &hook);
    if (!statement) {
        const Entry *unseen = page->is_program ? NULL : written_by(loading, NULL, "statement", line, &hook);
        if (unseen) fail_unused(line, unseen);
        return false;
    }
    run_slot(loading, statement->line, &hook);
    run_slot(loading, statement->does, &hook);
    if (hook.declined) return false;
    if (hook.replace.length) in_place_of(page, hook.replace, statement->home);
    return true;
}
static void read_sentence(Page *page, Line *line) {
    if (read_statement(page, line)) return;
    no_use(line, page->is_program);
    if (page->is_program) {
        write_out(page->loading, &line->below, line);
        push(&page->loading->program->main, line);
        return;
    }
    bool to_kernel = !strncmp(line->text, "self[", 5) || !strncmp(line->text, "kernel[", 7);
    if (to_kernel) fail(line, "to reach the kernel, write `kernel as NAME` under `resources`");
    fail(line, "a library holds words only");
}
static void read_line(Page *page, Line *line) {
    Loading *loading = page->loading;
    bool runs_now = reaching(line->text, line->source->kernel) == line->text;
    if (runs_now) { push(&page->waiting, line); return; }
    run_waiting(page);

    bool uneven = line->about && line->about < line->below.length;
    if (uneven && !begins_word(loading, line)) fail(line->below.at[line->about], "this indentation matches no line above");

    if (declares(loading, line)) { none_open(page); return; }
    const Header header = header_of(page, line);
    if (header.language) { read_word(page, &header); return; }
    none_open(page);
    if (header.modifiers.length) fail(line, "a word was expected here");
    read_sentence(page, line);
}

/* ---- a file */
static void read_page(Page *page) {
    set_source(&page->lines, page->source);
    use_resources(page);
    lay_out(page);
    for (; page->at < page->lines.length; page->at = page->next) {
        page->next = page->at + 1;
        read_line(page, page->lines.at[page->at]);
    }
    run_waiting(page);
    none_open(page);
    finish_unwritten(page);
    page->source->read = true;
}
Source *load_file(Loading *loading, const char *path, Role role) {
    const char *whole = real_path(path); /* one file, however it is reached */
    if (!whole) whole = path;
    each(Source, file, &loading->files) if (same_text(file->path, whole)) return file;
    Source *file = take(sizeof *file);
    file->path = whole;
    push(&loading->files, file); /* before its lines: a file it uses may use it back */
    Page page = {.loading = loading, .source = file, .is_program = role == THE_PROGRAM, .lines = read_file(path)};
    read_page(&page);
    return file;
}

/* ---- a program */
static Loading nothing_yet(const char *app) {
    Program *program = take(sizeof *program);
    program->app = app, program->state = program->told = "";
    return (Loading){.program = program};
}
Program *load(const char *file, const char *app) {
    if (!is_there(file)) fail(NULL, "there is no file or folder called %s here", file);
    use_packages(app_folder(file));
    Loading loading = nothing_yet(app);
    Program *program = loading.program;
    program->top = load_file(&loading, file, THE_PROGRAM);
    one_meaning(program);
    lines_reader(&loading, program->top);
    if (bodies_to_write) commands_of(&loading); /* a command of a language was asked for */
    program->state = state_of(&loading, program->top, NULL);
    return program;
}
/* The lines of COMMAND as an app, that sees what its file sees. */
Program *load_command(const Command *command) {
    use_other_packages(app_folder(command->file));
    Loading loading = nothing_yet("");
    Program *program = loading.program;
    Source *file = program->top = load_file(&loading, command->file, A_LIBRARY);
    one_meaning(program);

    Page page = {.loading = &loading, .source = file, .is_program = true};
    each(Line, line, &command->line->below) push(&page.lines, line);
    set_source(&page.lines, file);
    lay_out(&page);
    each(Line, line, &page.lines) push(&program->main, line); /* after what the files share */
    lines_reader(&loading, file);
    program->state = state_of(&loading, file, NULL);
    return program;
}

/* ---- every library of every package, to say which one a line wants */
static void load_folder(Loading *loading, const char *folder, Depth depth) {
    const List files = files_in(folder, depth);
    each(const char, file, &files) load_file(loading, file, A_LIBRARY);
}
static void load_package(Loading *loading, const Package *package) {
    load_folder(loading, package->folder, AT_ITS_TOP);
    const List names = names_in(package->folder);
    each(const char, name, &names) {
        if (*name == '.') continue;
        const char *folder = form("%s/%s", package->folder, name);
        bool part = *package->chapter ? part_in(package->folder, name) != NULL : is_folder(folder); /* what is no part of a chapter is read by its name alone */
        if (part) load_folder(loading, folder, WITH_ITS_PARTS);
    }
}
Program *load_all(void) {
    static bool going_on; /* a hook that is wrong is wrong in these files too: that is said as it is, with none looked through again */
    Loading loading = nothing_yet(NULL);
    if (going_on) return loading.program;
    remember(&going_on, sizeof going_on);
    going_on = true;
    const List packages = package_list();
    for (size_t p = 1; p < packages.length; p++) load_package(&loading, packages.at[p]); /* the first is the app */
    going_on = false;
    return loading.program;
}

/* ---- `def-phrase words` */
void list_words(Program *program, bool tabbed) {
    const Line asking = {.source = program->top};
    each(const Word, word, &program->words) {
        if (!sees(&asking, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Line *header = word->headers.at[k];
            const char *phrase = phrase_of(word, word->patterns.at[k]), *path = header->source->path;
            if (tabbed) printf("%s\t%s\t%d\n", phrase, path, header->number);
            else printf("%-44s %s:%d\n", phrase, last_name(path), header->number);
        }
    }
}
