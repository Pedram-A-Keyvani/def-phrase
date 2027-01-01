/* Running def-phrase while compiling. The lines are built into a program by the same compiler,
 * run, and what they say comes back; there is no second implementation of the language.
 * `self` is an ordinary table there: the library's lines fill it first and give it back last.
 * The work is done apart (system/memory.c), so nothing the compiler holds is touched, and what a program
 * said is kept under a name made from its C, but when it reaches outside itself (`WORD["outside"]`). */
#include "../inside.h"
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

typedef struct { Program *program; const Line *where; List lines; const char *state, *answer; } Running;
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
        changes(word, sizeof *word); /* and what else is worked out of it for these lines */
        word->body = NULL, word->proving = NULL, word->promises = word->needed = word->choices = (List){0}, word->choices_known = false;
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
    result = form("%s%c%s", used.at, USED, result);
    if (!outside) write_once(r->answer, result, strlen(result));
    return result;
}

/* The same lines, of the same files, told the same: what they said is known with nothing read or written in C. */
static void file_hashed(Source *file, List *seen, unsigned long long *hash) {
    for (size_t i = 0; i < seen->length; i++) if (seen->at[i] == file) return;
    push(seen, file);
    if (!file->hash) file->hash = hash_of(contents(file->path), HASH);
    *hash = hash_of(form("%016llx", file->hash), hash_of(file->path, *hash));
    for (size_t i = 0; i < file->uses.length; i++) file_hashed(file->uses.at[i], seen, hash);
}
static void lines_hashed(const List *lines, List *seen, unsigned long long *hash) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        *hash = hash_of(line->text, *hash);
        const Source *from[] = {line->source, line->also, line->words_of};
        for (int n = 0; n < 3; n++) if (from[n]) file_hashed((Source *)from[n], seen, hash);
        *hash = hash_of("(", *hash), lines_hashed(&line->below, seen, hash), *hash = hash_of(")", *hash);
    }
}
static const char *answer_of(const List *lines, const char *state) {
    List seen = {0};
    unsigned long long hash = hooks_hash(hash_of(state, hash_of(kernel_home(), hash_of(BUILD, HASH))));
    lines_hashed(lines, &seen, &hash);
    return form("%s/answer-%016llx", cache_folder(), hash);
}

/* what the lines said, of all that GOT has: the words they use are marked, and what they told is kept */
static const char *used_here(Program *program, char *got) {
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

const char *compile_time(Program *program, const Line *where, List lines, const char *state) {
    List all = {0};
    wrap_first(&all, where, ((Line *)lines.at[0])->source);
    for (size_t i = 0; i < lines.length; i++) push(&all, lines.at[i]);
    size_t length;
    const char *answer = answer_of(&all, state);
    char *got = (char *)bytes_of(answer, &length);
    if (got) return used_here(program, got);
    static int deep; /* lines run while compiling can need others run: never let them nest without end */
    remember(&deep, sizeof deep);
    if (deep == DEEPEST_RUN) fail(where, "this runs def-phrase while compiling, inside itself, without end");
    /* a program of its own, at a place no other has: what a library's C keeps of a program, it keeps by its place */
    Program *own_program = malloc(sizeof *own_program);
    if (!own_program) fail(where, "cannot run this while compiling");
    *own_program = *program;
    deep++;
    got = (char *)apart(run_lines, &(Running){own_program, where, all, state, answer});
    deep--;
    return used_here(program, got);
}
