/* The commands.
 *
 *     what is asked, and how each is used                     asked.c
 *     those of the kernel                                     here
 *     any other is one of the program's language:             of_language.c
 *     in C, or told in def-phrase, which is an app            told_command.c
 *     that is given the program as records:                   told_program.c
 *     its sentences, and the words they say                   sentences.c, vocabulary.c */
#include <stdio.h>
#include "asked.h"
#include "../making/making.h"

static int say(const char *text) { return fputs(text, stdout) < 0; }
static int all_said(void) { return fflush(stdout) != 0; }

/* ---- packages */
static int start_package(const char *folder, const char *library) {
    new_package(folder, library);
    printf("next: `def-phrase run %s` runs it, and `def-phrase help %s` lists what its language can do\n", folder, folder);
    return all_said();
}
static int change_package(const Asked *asked) {
    const char *folder = app_folder(is_folder(asked->program) ? form("%s/package.txt", asked->program) : asked->program);
    if (asked->ask == ASK_ADD) add_package(folder, asked->more, asked->name);
    else if (asked->ask == ASK_REMOVE) remove_package(folder, asked->more);
    else if (asked->ask == ASK_INSTALL) install_packages(folder);
    else list_packages(folder);
    return all_said();
}

/* ---- programs */
const char *file_of(const char *program) {
    if (!is_folder(program)) return program;
    const char *start = start_of(program);
    if (!start) fail(NULL, "%s/package.txt has no `start FILE` line: add one, or say which file to use", program);
    return form("%s/%s", program, start);
}
static int tell_problems(Program *program, const Asked *asked) {
    work_out(program); /* the first is told, and ends it */
    if (asked->json) say("[]\n");
    return all_said();
}
static int tell_words(Program *program, const Asked *asked) {
    list_words(program, asked->tabs);
    return all_said();
}
static int tell_proofs(Program *program) {
    size_t left;
    prove_all(work_out(program));
    return say(report_proofs(program, &left));
}
static int make_app(Program *program, const Asked *asked, const char *file) {
    const char *c = translate(program);
    size_t left;
    const char *proofs = report_proofs(program, &left);
    if (asked->ask == ASK_BUILD && left) {
        fprintf(stderr, "%sa program is built when all of it is proven; `def-phrase run %s` runs it as it is\n", proofs, file);
        return 1;
    }
    if (asked->ask == ASK_BUILD) return build_app(c, asked->more);
    if (left) fprintf(stderr, "not proven: %zu, as `def-phrase proofs %s` shows\n", left, file), fflush(stderr);
    return run_app(c);
}
static int do_with_program(const Asked *asked) {
    reading_only |= asked->ask == ASK_PROBLEMS || asked->ask == ASK_WORDS;
    if (asked->ask == ASK_PROBLEMS) tell_problems_to(asked->json ? A_TOOL_OF_JSON : A_TOOL);
    const char *file = file_of(asked->program);
    Program *program = load(file, asked->program);
    switch (asked->ask) {
    case ASK_WORDS: return tell_words(program, asked);
    case ASK_PROBLEMS: return tell_problems(program, asked);
    case ASK_KINDS: return say(report(work_out(program)));
    case ASK_PROOFS: return tell_proofs(program);
    case ASK_C: return say(translate(program));
    default: return make_app(program, asked, file);
    }
}

/* ---- any */
static int do_kernel_command(const Asked *asked) {
    switch (asked->ask) {
    case ASK_NEW: return start_package(asked->program, asked->library);
    case ASK_ADD: case ASK_REMOVE: case ASK_INSTALL: case ASK_LIST: return change_package(asked);
    default: return do_with_program(asked);
    }
}
int do_command(const List *words) {
    if (!words->length) tell_usage();
    const char *command = words->at[0];
    bool version = same(command, "version") || same(command, "--version");
    if (version && words->length == 1) return printf("def-phrase %s\n", DEF_PHRASE_VERSION) < 0;
    if (kernel_has(command)) {
        const Asked asked = asked_by(*words);
        return do_kernel_command(&asked);
    }
    if (*command == '-') tell_usage();
    return do_language_command(words);
}
