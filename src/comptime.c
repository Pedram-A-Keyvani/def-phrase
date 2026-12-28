/* Running def-phrase while compiling. The lines are built into a program by the same compiler,
 * run, and what they say comes back; there is no second implementation of the language.
 * `self` is an ordinary table there: the library's lines fill it first and give it back last.
 * The work is done apart (memory.c), so nothing the compiler holds is touched, and what a program
 * said is kept under a name made from its C, but when it reaches outside itself (`WORD["outside"]`). */
#include "inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEEPEST_RUN 8

Line *line_of(const Line *where, const char *text) {
    Line *line = take(sizeof *line);
    *line = (Line){.file = where->file, .text = text, .number = where->number, .source = where->source, .sees_all = true};
    return line;
}

/* what is said and what is told, with this between them in the cache */
#define BETWEEN '\035'
#define USED '\036' /* ends the numbers of the words used */

typedef struct { Program *program; const Line *where; List lines; const char *state; } Running;
/* the numbers of the words the lines use, what the lines say, and what they tell */
/* they stopped: SAID is `FILE, line N: WHY` and the line. The line they run for is at fault, so it is told why */
static _Noreturn void stopped(const Line *where, const char *said) {
    const char *end = strchr(said, '\n'), *line = strstr(said, ", line "), *why = line ? strstr(line, ": ") : NULL;
    if (!end || !why || why > end) fputs(said, stderr), fail(where, "this stopped while running at compile time");
    const char *file = said;
    for (const char *c = said; c < line; c++)
        if (*c == '/') file = c + 1;
    int number = atoi(line + 7); /* counted from WHERE in its own file, see `counted_from` */
    if (!strncmp(said, where->file, line - said) && !where->file[line - said]) number += where->number;
    fail(where, "%.*s (%.*s:%d, run while compiling)", (int)(end - why - 2), why + 2, (int)(line - file), file, number);
}
static const char *run_lines(void *given) {
    const Running *r = given;
    Program *program = r->program;
    program->main = r->lines;
    program->reached_only = true, program->counted_from = r->where;
    program->made = (List){0};
    for (size_t i = 0; i < program->words.length; i++) {
        Word *word = program->words.at[i];
        word->body = NULL, word->proving = NULL, word->promises = word->needed = (List){0};
    }
    const char *c = translate(program);
    /* the words these lines use, for `def-phrase check` */
    int *uses = take((program->words.length + 1) * sizeof *uses);
    count_uses(program, read_all(program), uses);
    Text used = {0};
    add(&used, "%s", "");
    bool outside = false; /* what they say can change with no line changed: a file, the clock */
    for (size_t i = 0; i < program->words.length; i++)
        if (uses[i]) add(&used, "%zu ", i), outside |= ((Word *)program->words.at[i])->outside;
    unsigned long long hash = hash_of(r->state, hash_of(c, hash_of(contents(form("%s/runtime/dl.c", kernel_home())), hash_of(contents(form("%s/runtime/dl.h", kernel_home())), HASH))));
    size_t length;
    const char *kept = form("%s/run-%016llx", cache_folder(), hash), *result = outside ? NULL : bytes_of(kept, &length);
    if (!result) {
        const char *file = own(kept), *output = form("%s.out", file), *state = form("%s.state", file), *told = form("%s.told", file), *errors = form("%s.errors", file);
        /* kept apart from what it says: with one word more in the program, the same lines are run again, not built again */
        const char *wrong_c = "this does not compile while compiling", *ready = kept_program("line", 60, c, "-O0", r->where, wrong_c), *mine = ready ? NULL : program_file(file);
        if (mine && !build_c(c, mine, "-O0")) fail(r->where, "%s", wrong_c);
        write_whole(state, r->state, strlen(r->state));
        List run = {0};
        push(&run, (void *)(ready ? ready : mine));
        const char *counting = getenv("DEF_PHRASE_COUNT_OBJECTS"); /* asked of the app, not of this */
        if (counting) counting = copy(counting, strlen(counting));
        environment("DEF_PHRASE_COUNT_OBJECTS", NULL);
        environment("DEF_PHRASE_STATE", state), environment("DEF_PHRASE_TOLD", told);
        int status = start(&run, output, errors);
        environment("DEF_PHRASE_STATE", NULL), environment("DEF_PHRASE_TOLD", NULL);
        environment("DEF_PHRASE_COUNT_OBJECTS", counting);
        result = form("%s%c%s", contents(output), BETWEEN, contents(told));
        const char *wrong = contents(errors);
        if (mine) remove(mine);
        remove(output), remove(state), remove(told), remove(errors);
        if (status) stopped(r->where, wrong);
        fputs(wrong, stderr);
        if (!outside) write_once(kept, result, strlen(result));
    }
    return form("%s%c%s", used.at, USED, result);
}

const char *compile_time(Program *program, const Line *where, List lines, const char *state) {
    List all = {0};
    wrap(&all, where, ((Line *)lines.at[0])->source, true);
    for (size_t i = 0; i < lines.length; i++) push(&all, lines.at[i]);
    static int deep; /* lines run while compiling can need others run: never let them nest without end */
    remember(&deep, sizeof deep);
    if (deep == DEEPEST_RUN) fail(where, "this runs def-phrase while compiling, inside itself, without end");
    /* a program of its own, at a place no other has: what a library's C keeps of a program, it keeps by its place */
    Program *own_program = malloc(sizeof *own_program);
    if (!own_program) fail(where, "cannot run this while compiling");
    *own_program = *program;
    deep++;
    char *got = (char *)apart(run_lines, &(Running){own_program, where, all, state});
    deep--;
    char *said = strchr(got, USED);
    *said++ = 0;
    for (char *n = got, *end; *n; n = end) {
        size_t number = strtoul(n, &end, 10);
        if (end == n) break;
        ((Word *)program->words.at[number])->used_while_compiling = true;
    }
    char *between = strrchr(said, BETWEEN);
    program->told = between ? between + 1 : "";
    if (between) *between = 0;
    return said;
}
