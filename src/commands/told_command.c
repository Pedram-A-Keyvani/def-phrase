/* A command told in def-phrase: `hook command NAME from FILE`, with what it does under it. FILE is read only when somebody asks for the
 * command, so a library may have as many as it likes, and no program is compiled slower for them. The lines are an app of their own,
 * built once and kept; it is given the program as records, as lines that run while compiling are given `self`. */
#include <stdio.h>
#include <stdlib.h>
#include "told_program.h"
#include "../load/texts.h"

/* ---- the app that is kept
 * It is as it was while none of its files changed. A file beside it has their names: first the app, and then `NUMBER PATH` for each,
 * with the number that its text had. */
static unsigned long long number_of(const char *path) { return hash_of(contents(path), HASH); }
static const char *name_at(const char **at) { /* the next line, without its end */
    const char *line = next_line(at);
    return line ? copy(line, strcspn(line, "\r\n")) : NULL;
}
static bool is_unchanged(const char *line) {
    const char *path = line + strcspn(line, " ") + 1;
    return is_there(path) && number_of(path) == strtoull(line, NULL, 16);
}
static const char *app_kept(const char *names) { /* or NULL */
    const char *at = contents(names), *app = name_at(&at);
    if (!app || !is_there(app)) return NULL;
    for (const char *line; (line = name_at(&at));) if (!is_unchanged(line)) return NULL;
    used_now(app);
    return app;
}
static void add_file(Text *out, const char *path) { add(out, "%016llx %s\n", number_of(path), path); }
static void add_files(Text *out, const Source *file, List *seen) { /* it, and those it uses */
    if (has_item(seen, file)) return;
    push(seen, (void *)file);
    add_file(out, file->path);
    each(const Source, used, &file->uses) add_files(out, used, seen);
}
static void keep_names(const char *names, const char *app, const Source *top) {
    Text out = {0};
    List seen = {0};
    add(&out, "%s\n", app);
    add_files(&out, top, &seen);
    add_file(&out, form("%s/runtime/dl.c", kernel_home()));
    add_file(&out, form("%s/runtime/dl.h", kernel_home()));
    write_whole(names, out.at, out.length);
}

/* ---- made */
typedef struct { const Command *command; const char *names; } Making;
static const char *made_app(void *given) {
    const Making *making = given;
    const Command *command = making->command;
    Program *program = load_command(command);
    program->reached_only = true;
    const char *c = translate(program), *wrong = form("the command `%s` does not compile", command->name);
    const char *app = kept_program("command", 20, c, "-O0", command->line, wrong);
    if (app) {
        keep_names(making->names, app, program->top);
        return app;
    }
    app = program_file(form("%s/command", temporary_folder())); /* nothing can be kept here */
    if (!build_c(c, app, "-O0")) fail(command->line, "%s", wrong);
    return app;
}
static const char *app_of(const Command *command) {
    const unsigned long long where = hooks_hash(hash_of(command->file, hash_of(kernel_home(), hash_of(BUILD, HASH))));
    const char *names = form("%s/command-%016llx.files", cache_folder(), hash_of(lines_text(&command->line->below), where));
    const char *app = app_kept(names);
    return app ? app : apart(made_app, &(Making){command, names});
}

/* ---- and run */
int run_command(const Command *command, Program *program, const char *const *given) {
    const char *told = program_told(program, command, given), *app = app_of(command);
    const char *records = own(form("%s/asked", cache_folder()));
    write_whole(records, told, strlen(told));
    environment("DEF_PHRASE_STATE", records);
    List run = {0};
    push(&run, (void *)app);
    int status = start(&run, NULL, NULL);
    remove(records);
    return status;
}
