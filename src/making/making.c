/* C becomes an app.
 *
 *     which C compiler does it                         compiler.c
 *     the C and the runtime are compiled and linked    here
 *     what was built is kept, to be run again          keeping.c */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "making.h"
#include "compiler.h"
#include "../load/texts.h"

/* ---- how it is compiled: for speed, when nothing else is asked
 * Where a function starts can make the same code an eighth slower: each starts where 32 bytes do, as its loops do. And some Intel
 * processors run a loop at half speed when a jump crosses a 32-byte boundary: the assembler is asked to keep jumps clear of them. */
#if defined(__x86_64__) || defined(__i386__)
#define FASTER " -Wa,-mbranches-within-32B-boundaries"
#else
#define FASTER ""
#endif
#ifdef _WIN32
#define ALONE " -static" /* an app has all it needs inside it, so that it runs where no C compiler is */
#else
#define ALONE ""
#endif
static const char *flags_or_ours(const char *flags) { return flags ? flags : "-O3 -flto=auto -falign-functions=32 -falign-jumps=32 -falign-loops=32" FASTER ALONE; }
static const char *runtime_file(const char *name) { return form("%s/runtime/%s", kernel_home(), name); }
unsigned long long made_with(const char *flags) {
    unsigned long long hash = hash_of(flags_or_ours(flags), hash_of(compiler_stamp(), HASH));
    return hash_of(contents(runtime_file("dl.h")), hash_of(contents(runtime_file("dl.c")), hash));
}

/* ---- compiling */
static void push_words(List *arguments, const char *text) {
    char *rest = copy(text, strlen(text));
    for (char *word; (word = strtok_r(rest, " ", &rest));) push(arguments, word);
}
static bool compiled(const char *flags, const List *what) {
    List arguments = {0};
    push(&arguments, (void *)c_compiler());
    push_words(&arguments, flags_or_ours(flags));
    push_words(&arguments, "-std=gnu17 -D_GNU_SOURCE -w -I");
    push(&arguments, form("%s/runtime", kernel_home()));
    each(char, word, what) push(&arguments, word);
    return !start(&arguments, NULL, NULL);
}
/* The runtime, compiled once for these flags and kept: with -flto it is still optimized together with the program when they are linked,
 * so the app is the same as when both are compiled at once. Where nothing can be kept it is its C, compiled with the program. */
static const char *runtime_for(const char *flags) {
    const char *folder = cache_folder(), *object = form("%s/runtime-%016llx.o", folder, made_with(flags)), *source = runtime_file("dl.c");
    if (is_there(object)) return object;
    if (access(folder, W_OK)) return source;
    const char *mine = own(object);
    List what = {0};
    push_words(&what, "-frandom-seed=runtime -c"); /* the seed makes it the same each time: another run may put its own in the place of one being linked */
    push(&what, (void *)source), push(&what, "-o"), push(&what, (void *)mine);
    if (compiled(flags, &what) && kept_as(mine, object)) return object;
    remove(mine);
    return source;
}

/* ---- building */
static void push_links(List *what, const char *c) { /* the first line of the C says what else it is linked with */
    const size_t mark = strlen(LINKS_WITH);
    if (strncmp(c, LINKS_WITH, mark)) return;
    List names = {0};
    push_words(&names, copy(c + mark, strcspn(c + mark, "*")));
    each(const char, name, &names) push(what, form("-l%s", name));
}
static void write_c(const char *path, const char *c) {
    FILE *file = fopen(path, "wb");
    if (!file || fputs(c, file) < 0 || fclose(file)) fail(NULL, "cannot write %s", path);
}
bool build_c(const char *c, const char *out, const char *flags) {
    const char *source = form("%s.c", out);
    write_c(source, c);
    bool in_a_hurry = flags && same(flags, "-O0"); /* the runtime, which is kept, need not be */
    List what = {0};
    push(&what, (void *)source), push(&what, (void *)runtime_for(in_a_hurry ? "-O2" : flags));
    push(&what, "-o"), push(&what, (void *)out);
    push_words(&what, "-lm -pthread");
    if (network_library()) push(&what, (void *)network_library());
    push_links(&what, c);
    bool built = compiled(flags, &what);
    if (!getenv("DEF_PHRASE_KEEP_C")) remove(source);
    return built;
}

/* ---- the app of a program */
static const char *flags_asked(void) { return getenv("DEF_PHRASE_CFLAGS"); }
static const char *not_built(void) { return form("%s could not compile the program%s", c_compiler(), needs_make()); }
int build_app(const char *c, const char *out) {
    if (!build_c(c, out, flags_asked())) fail(NULL, "%s", not_built());
    return 0;
}
const char *temporary_folder(void) {
    const char *in = folder_for_a_while(), *folder = new_folder(form("%s/def-phrase-", in));
    if (!folder) fail(NULL, "cannot make a temporary folder in %s: set TMPDIR to a folder you can write to", in);
    return folder;
}
static int run_once(const char *c) { /* and nothing is left of it */
    const char *folder = temporary_folder(), *app = program_file(form("%s/program", folder));
    int status = 1;
    if (build_c(c, app, flags_asked())) {
        List run = {0};
        push(&run, (void *)app);
        status = start(&run, NULL, NULL);
        remove(app);
    }
    if (!getenv("DEF_PHRASE_KEEP_C")) rmdir(folder);
    return status;
}
int run_app(const char *c) {
    const char *app = kept_program("app", 20, c, flags_asked(), NULL, not_built());
    if (!app) return run_once(c);
    List run = {0};
    push(&run, (void *)app);
    become(&run);
}
