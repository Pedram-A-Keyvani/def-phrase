/* The C of a library's hooks is part of the compiler: a compiler is made of this one's objects and
 * the hooks', and does the work in the place of this one. It is kept, so that is done once for hooks
 * that have not changed. Nothing is loaded into a compiler that runs, which each system does its own way.
 *
 * In the cache folder, `hooks-ID/` is for this compiler: HASH.o, the hooks of one file, under a name made
 * from their C; `compiler-HASH`, a compiler with some of them; and `latest`, which says the last one
 * made, the one before it, and what hooks the last one has, a line for each: HASH and its numbers. */
#include "def-phrase.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char *cache_folder(void) {
    const char *set = getenv("DEF_PHRASE_CACHE"), *xdg = getenv("XDG_CACHE_HOME"), *home = getenv("HOME");
    const char *folder = set ? set : xdg ? form("%s/def-phrase", xdg) : home ? form("%s/.cache/def-phrase", home) : "/tmp/def-phrase-cache";
    for (const char *c = folder + 1; *c; c++)
        if (*c == '/') mkdir(copy(folder, c - folder), 0777);
    mkdir(folder, 0777);
    return folder;
}
unsigned long long hash_of(const char *text, unsigned long long hash) {
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) hash = (hash ^ *c) * 1099511628211ull;
    return hash;
}
char *contents(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) return "";
    Text out = {0};
    char buffer[4096];
    size_t got;
    while ((got = fread(buffer, 1, sizeof buffer, file)) > 0) add(&out, "%.*s", (int)got, buffer);
    fclose(file);
    return out.at ? out.at : "";
}

/* the files C includes from the folder, `#include "NAME"`, and those they include: their text is
 * part of the name the compiled hooks are kept under */
static unsigned long long included(const char *c, const char *folder, unsigned long long hash, int depth) {
    for (const char *at = strstr(c, "#include \""); at && depth < 8; at = strstr(at + 1, "#include \"")) {
        const char *name = at + 10, *end = strchr(name, '"');
        if (!end) break;
        const char *path = form("%s/%.*s", folder, (int)(end - name), name), *text = contents(path);
        if (!*text) continue; /* def-phrase.h, found beside the kernel */
        hash = included(text, folder, hash_of(text, hash_of(path, hash)), depth + 1);
    }
    return hash;
}

/* ---- the hooks this compiler has: written for each one made (`table`); none in the one `make` makes */
extern const BuiltIn built_in[];
static List used; /* of char: the hashes of those this run asked for */
static const BuiltIn *has(const char *hash) {
    for (const BuiltIn *b = built_in; b->hash; b++)
        if (!strcmp(b->hash, hash)) return b;
    return NULL;
}
HookFunction hook_function(const char *hash, int number) {
    for (const BuiltIn *b = has(hash); b && b->hash && !strcmp(b->hash, hash); b++)
        if (b->number == number) return b->function;
    return NULL;
}

/* ---- starting again, as a compiler that has them */
static char **arguments; /* as this one was started, without its name */
static int turns;        /* how many compilers were started for this, one by another: each has the hooks of one more file */
static bool in_copy;     /* a copy of the compiler, that runs something while compiling */
void in_a_copy(void) { in_copy = true; }
static const char *made_folder(void) {
    const char *folder = form("%s/hooks-%016llx", cache_folder(), hash_of(kernel_home(), hash_of(BUILD, HASH)));
    mkdir(folder, 0777);
    return folder;
}
static List lines_in(const char *path) {
    List lines = {0};
    for (char *line = strtok(contents(path), "\n"); line; line = strtok(NULL, "\n")) push(&lines, line);
    return lines;
}
static bool is_there(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file) fclose(file);
    return file;
}
static void write_whole(const char *path, const char *text) { /* no one sees a part of it */
    const char *own = form("%s.%d", path, (int)getpid());
    FILE *file = fopen(own, "wb");
    if (!file || fputs(text, file) < 0 || fclose(file) || rename(own, path)) fail(NULL, "cannot write %s", path);
}
static _Noreturn void as(const char *compiler) {
    List all = {0};
    push(&all, (void *)compiler), push(&all, "--with-hooks"), push(&all, form("%d", turns + 1));
    for (char **a = arguments; *a; a++) push(&all, *a);
    become(&all);
}
_Noreturn void start_again(void) {
    if (in_copy) fflush(NULL), _exit(START_AGAIN); /* the compiler it is a copy of does */
    List latest = lines_in(form("%s/latest", made_folder()));
    if (turns > 1000 || !latest.length) fail(NULL, "the compiler cannot be started with the hooks it needs, in %s", made_folder());
    as(form("%s/%s", made_folder(), (char *)latest.at[0]));
}
/* The whole command, by the compiler made last; it comes back when this one is to do it. */
void done_by_latest(int *count, char ***given) {
    if (*count > 2 && !strcmp((*given)[1], "--with-hooks")) turns = atoi((*given)[2]), *given += 2, *count -= 2; /* started by another */
    arguments = *given + 1;
    if (built_in[0].hash || (*count == 2 && !strcmp((*given)[1], "--version"))) return;
    List latest = lines_in(form("%s/latest", made_folder()));
    if (!latest.length) return;
    const char *compiler = form("%s/%s", made_folder(), (char *)latest.at[0]);
    if (is_there(compiler)) as(compiler);
}

/* ---- making one */
#define MOST_HOOKS 40 /* files of hooks a compiler has: those made longest ago go */
static const char *in_c(const char *text) { /* a text, as C writes it */
    Text out = {0};
    add(&out, "\"");
    for (const char *c = text; *c; c++) add(&out, strchr("\"\\", *c) ? "\\%c" : "%c", *c);
    add(&out, "\"");
    return out.at;
}
/* the C that says what hooks there are, for SET: a line of `latest` for each file */
static const char *table(const List *set) {
    Text functions = {0}, rows = {0};
    add(&functions, "#include \"def-phrase.h\"\n"), add(&rows, "%s", "");
    for (size_t i = 0; i < set->length; i++) {
        const char *hash = copy(set->at[i], strcspn(set->at[i], " "));
        for (const char *n = strchr(set->at[i], ' '); n; n = strchr(n + 1, ' ')) {
            add(&functions, "void hook_%s_%d(Hook *);\n", hash, atoi(n + 1));
            add(&rows, "    {\"%s\", %d, hook_%s_%d},\n", hash, atoi(n + 1), hash, atoi(n + 1));
        }
    }
    add(&functions, "const BuiltIn built_in[] = {\n%s    {0}};\nconst char *const built_home = %s;\n", rows.at, in_c(kernel_home()));
    return functions.at;
}
/* the compiler that has SET, linked unless it is there; NULL when it cannot be, with why in *WHY */
static const char *linked(const List *set, const char **why) {
    const char *folder = made_folder(), *c = table(set), *name = form("compiler-%016llx", hash_of(c, HASH));
    const char *path = form("%s/%s", folder, name), *own = form("%s.%d", path, (int)getpid());
    if (is_there(path)) return name;
    const char *source = form("%s.c", own), *errors = form("%s.errors", own);
    write_whole(source, c);
    List link = {0};
    push(&link, (void *)c_compiler()), push(&link, "-I"), push(&link, form("%s/src", kernel_home())), push(&link, (char *)source);
    char *objects = copy(OBJECTS, strlen(OBJECTS));
    for (char *object = strtok(objects, " "); object; object = strtok(NULL, " ")) push(&link, form("%s/build/%s.o", kernel_home(), object));
    for (size_t i = 0; i < set->length; i++) push(&link, form("%s/%.*s.o", folder, (int)strcspn(set->at[i], " "), (char *)set->at[i]));
    push(&link, "-o"), push(&link, (char *)own);
    bool made = !start(&link, errors) && !rename(own, path);
    *why = contents(errors);
    remove(source), remove(errors);
    if (!made) remove(own);
    return made ? name : NULL;
}
static bool with_hash(const List *set, const char *line) {
    size_t length = strcspn(line, " ");
    for (size_t i = 0; i < set->length; i++)
        if (!strncmp(set->at[i], line, length) && strcspn(set->at[i], " ") == length) return true;
    return false;
}
/* The hooks of one file, whose C is SOURCE, with `HOOK(NUMBER)` for the name of each of NUMBERS (` 12 40`);
 * `#include "..."` finds files in the folder INCLUDE. Gives what `hook_function` finds them by. When this
 * compiler has not got them, one is made that has, and does it all from the start. */
const char *hooks_of(const char *source, const char *include, const char *numbers) {
    const char *hash = form("%016llx", included(source, include, hash_of(numbers, hash_of(source, HASH)), 0));
    const char *mine = form("%s%s", hash, numbers);
    if (has(hash)) {
        if (!with_hash(&used, mine)) push(&used, (void *)mine);
        return hash;
    }
    const char *folder = made_folder(), *object = form("%s/%s.o", folder, hash);
    if (!is_there(object)) {
        const char *own = form("%s.%d", object, (int)getpid()), *c = form("%s.c", own);
        write_whole(c, form("#define HOOK(number) hook_%s_##number\n%s", hash, source));
        List compile = {0};
        const char *const all[] = {c_compiler(), "-std=gnu17", "-D_GNU_SOURCE", "-O1", "-w", "-I", form("%s/src", kernel_home()), "-I", include, "-c", c, "-o", own};
        for (size_t i = 0; i < sizeof all / sizeof *all; i++) push(&compile, (void *)all[i]);
        bool made = !start(&compile, NULL);
        if (getenv("DEF_PHRASE_KEEP_C")) rename(c, form("%s/%s.c", folder, hash));
        else remove(c);
        if (!made) remove(own), fail(NULL, "the C of the hooks does not compile");
        if (rename(own, object)) fail(NULL, "cannot keep %s", object);
    }
    /* with those of the last one made, so that programs of other libraries find theirs in it too */
    const char *latest = form("%s/latest", folder), *why = "";
    List before = lines_in(latest), set = {0};
    push(&set, (void *)mine);
    for (size_t i = 0; i < used.length; i++) if (!with_hash(&set, used.at[i])) push(&set, used.at[i]);
    size_t needed = set.length;
    for (size_t i = 2; i < before.length && set.length < MOST_HOOKS; i++)
        if (!with_hash(&set, before.at[i]) && is_there(form("%s/%.*s.o", folder, (int)strcspn(before.at[i], " "), (char *)before.at[i]))) push(&set, before.at[i]);
    const char *name = linked(&set, &why);
    if (!name && set.length > needed) set.length = needed, name = linked(&set, &why); /* two libraries' hooks may not go together: only this program's */
    if (!name) fail(NULL, "%sthe hooks cannot be joined to the compiler: what the C of hooks shares in a file is `static`, as other files may have the same names", why);
    Text said = {0};
    add(&said, "%s\n%s\n", name, before.length ? (char *)before.at[0] : name);
    for (size_t i = 0; i < set.length; i++) add(&said, "%s\n", (char *)set.at[i]);
    write_whole(latest, said.at);
    if (before.length > 1 && strcmp(before.at[1], name) && strcmp(before.at[1], before.at[0])) remove(form("%s/%s", folder, (char *)before.at[1]));
    start_again();
}
