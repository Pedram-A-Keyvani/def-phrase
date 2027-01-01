/* Hooks: what a library has the compiler do.
 *
 *     one told in C is made part of the compiler             here
 *     one told in def-phrase is run as a program is          comptime.c
 *     `self`, which both see                                 views.c
 *     a compiler with no hooks in it yet                     plain.c
 *
 * The C of a library's hooks is part of the compiler: a compiler is made of this one's objects and
 * the hooks', and does the work in the place of this one. It is kept, so that is done once for hooks
 * that have not changed. Nothing is loaded into a compiler that runs, which each system does its own way.
 *
 * In the cache folder, `hooks-ID/` is for this compiler: HASH.o, the hooks of one file, under a name made
 * from their C; `compiler-HASH`, a compiler with some of them; and `latest`, which says the last one
 * made, the one before it, and what hooks the last one has, a line for each: HASH and its numbers. */
#include "../inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned long long hash_of(const char *text, unsigned long long hash) {
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) hash = (hash ^ *c) * 1099511628211ull;
    return hash;
}
char *contents(const char *path) {
    size_t length;
    char *all = bytes_of(path, &length);
    return all ? all : "";
}

/* the files C includes from the folder, `#include "NAME"`, and those they include: their text is
 * part of the name the compiled hooks are kept under */
static unsigned long long included(const char *c, const char *folder, unsigned long long hash, int depth) {
    for (const char *at = strstr(c, "#include \""); at && depth < 8; at = strstr(at + 1, "#include \"")) {
        const char *name = at + 10, *end = strchr(name, '"');
        if (!end) break;
        const char *path = form("%s/%.*s", folder, (int)(end - name), name), *text = contents(path);
        if (!*text) continue; /* def-phrase.h, found beside the kernel */
        hash = included(text, folder, hash_of(text, hash_of(copy(name, end - name), hash)), depth + 1);
    }
    return hash;
}

/* ---- the hooks this compiler has: written for each one made (`table`); none in the one `make` makes */
extern const BuiltIn built_in[];
static List used; /* of char: the hashes of those this run asked for */
unsigned long long hooks_hash(unsigned long long hash) {
    for (size_t i = 0; i < used.length; i++) hash = hash_of(used.at[i], hash);
    return hash;
}
void hooks_remember(void) { remember(&used, sizeof used); }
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
static List arguments;   /* as this one was started, without its name: main may move its own */
static int turns;        /* how many compilers were started for this, one by another: each has the hooks of one more file */
static const char *itself;
const char *this_compiler(void) { return itself; }
static const char *made_folder(void) {
    const char *folder = form("%s/hooks-%016llx", cache_folder(), hash_of(home_name(), hash_of(BUILD, HASH)));
    make_folders(folder);
    return folder;
}
static List lines_in(const char *path) {
    List lines = {0};
    for (char *line = strtok(contents(path), "\n"); line; line = strtok(NULL, "\n")) push(&lines, line);
    return lines;
}
static _Noreturn void as(const char *compiler) {
    List all = {0};
    push(&all, (void *)compiler), push(&all, "--with-hooks"), push(&all, form("%d", turns + 1));
    for (size_t i = 0; i < arguments.length; i++) push(&all, arguments.at[i]);
    become(&all);
}
static _Noreturn void start_again(void) {
    List latest = lines_in(form("%s/latest", made_folder()));
    if (turns > 1000 || !latest.length) fail(NULL, "the compiler cannot be started with the hooks it needs, in %s", made_folder());
    as(form("%s/%s", made_folder(), (char *)latest.at[0]));
}
/* The whole command, by the compiler made last; it comes back when this one is to do it. */
void done_by_latest(int *count, char ***given) {
    itself = **given;
    if (*count > 2 && !strcmp((*given)[1], "--with-hooks")) turns = atoi((*given)[2]), *given += 2, *count -= 2; /* started by another */
    for (int i = 1; i < *count; i++) push(&arguments, (*given)[i]);
    if (built_in[0].hash || (*count == 2 && !strcmp((*given)[1], "--version"))) return;
    List latest = lines_in(form("%s/latest", made_folder()));
    if (!latest.length) return;
    const char *compiler = form("%s/%s", made_folder(), (char *)latest.at[0]);
    if (is_there(compiler)) kernel_home(), as(compiler); /* with the files it works with there */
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
    add(&functions, "#include \"inside.h\"\n"), add(&rows, "%s", "");
    for (size_t i = 0; i < set->length; i++) {
        const char *hash = copy(set->at[i], strcspn(set->at[i], " "));
        for (const char *n = strchr(set->at[i], ' '); n; n = strchr(n + 1, ' ')) {
            add(&functions, "void hook_%s_%d(Hook *);\n", hash, atoi(n + 1));
            add(&rows, "    {\"%s\", %d, hook_%s_%d},\n", hash, atoi(n + 1), hash, atoi(n + 1));
        }
    }
    add(&functions, "const BuiltIn built_in[] = {\n%s    {0}};\nconst char *const built_home = %s;\nconst Packed packed[] = {{0}};\n", rows.at, in_c(kernel_home()));
    return functions.at;
}
/* This compiler's own objects, in the order `make` names them. One that was downloaded carries its sources in their
 * place, and compiles them here, once: they fit the C library and the C compiler of the computer it runs on. */
static List own_objects(void) {
    List all = {0};
    char *names = copy(OBJECTS, strlen(OBJECTS)), *rest;
    bool said = false;
    for (char *name = strtok_r(names, " ", &rest); name; name = strtok_r(NULL, " ", &rest)) {
        const char *slash = strrchr(name, '/'), *object = form("%s/build/%s.o", kernel_home(), slash ? slash + 1 : name); /* `load/word` is word.o */
        push(&all, (void *)object);
        if (is_there(object)) continue;
        if (!said) fprintf(stderr, "def-phrase: the first use on this computer: a few seconds to get ready\n"), said = true;
        make_folders(form("%s/build", kernel_home()));
        const char *mine = own(object);
        const char *const words[] = {c_compiler(), "-std=gnu17", "-O2", "-w", "-D__USE_MINGW_ANSI_STDIO=1", form("-DOBJECTS=\"%s\"", OBJECTS), form("-DBUILD=\"%s\"", BUILD),
                                     form("-DDEF_PHRASE_VERSION=\"%s\"", DEF_PHRASE_VERSION), "-c", form("%s/src/%s.c", kernel_home(), name), "-o", mine};
        List compile = {0};
        for (size_t i = 0; i < sizeof words / sizeof *words; i++) push(&compile, (void *)words[i]);
        if (start(&compile, NULL, NULL) || !kept_as(mine, object))
            remove(mine), fail(NULL, "def-phrase needs a C compiler (gcc 8 or clang 6, or newer), and `%s` could not compile it", c_compiler());
    }
    return all;
}
/* the compiler that has SET, linked unless it is there; NULL when it cannot be, with why in *WHY */
static const char *linked(const List *set, const char **why) {
    const char *folder = made_folder(), *c = table(set), *name = program_file(form("compiler-%016llx", hash_of(c, HASH)));
    const char *path = form("%s/%s", folder, name), *mine = own(path);
    if (is_there(path)) return name;
    const char *source = form("%s.c", mine), *errors = form("%s.errors", mine);
    write_whole(source, c, strlen(c));
    List link = {0};
    push(&link, (void *)c_compiler()), push(&link, "-I"), push(&link, form("%s/src", kernel_home())), push(&link, (char *)source);
    List objects = own_objects();
    for (size_t i = 0; i < objects.length; i++) push(&link, objects.at[i]);
    for (size_t i = 0; i < set->length; i++) push(&link, form("%s/%.*s.o", folder, (int)strcspn(set->at[i], " "), (char *)set->at[i]));
    push(&link, "-o"), push(&link, (char *)mine);
    bool made = !start(&link, NULL, errors) && kept_as(mine, path);
    *why = contents(errors);
    remove(source), remove(errors);
    if (!made) remove(mine);
    return made ? name : NULL;
}
static bool with_hash(const List *set, const char *line) {
    size_t length = strcspn(line, " ");
    for (size_t i = 0; i < set->length; i++)
        if (!strncmp(set->at[i], line, length) && strcspn(set->at[i], " ") == length) return true;
    return false;
}
/* C without the lines that say where it was written: it is the same C in another folder, or further down in its file */
static const char *placeless(const char *source) {
    Text out = {0};
    add(&out, "%s", "");
    for (const char *line = source, *end; *line; line = end) {
        end = line + strcspn(line, "\n"), end += *end == '\n';
        if (strncmp(line, "#line ", 6)) add(&out, "%.*s", (int)(end - line), line);
    }
    return out.at;
}
/* The hooks of one file, whose C is SOURCE, with `HOOK(NUMBER)` for the name of each of NUMBERS (` 12 40`);
 * `#include "..."` finds files in the folder INCLUDE. Gives what `hook_function` finds them by. When this
 * compiler has not got them, one is made that has, and does it all from the start. */
const char *hooks_of(const char *source, const char *include, const char *numbers) {
    const char *hash = form("%016llx", included(source, include, hash_of(numbers, hash_of(placeless(source), HASH)), 0));
    const char *mine = form("%s%s", hash, numbers);
    if (has(hash)) {
        if (!with_hash(&used, mine)) push(&used, (void *)mine);
        return hash;
    }
    const char *folder = made_folder(), *object = form("%s/%s.o", folder, hash);
    if (!is_there(object)) {
        const char *made_here = own(object), *c = form("%s.c", made_here), *all_c = form("#define HOOK(number) hook_%s_##number\n%s", hash, source);
        write_whole(c, all_c, strlen(all_c));
        List compile = {0};
        const char *const all[] = {c_compiler(), "-std=gnu17", "-D_GNU_SOURCE", "-O1", "-w", "-I", form("%s/src", kernel_home()), "-I", include, "-c", c, "-o", made_here};
        for (size_t i = 0; i < sizeof all / sizeof *all; i++) push(&compile, (void *)all[i]);
        bool made = !start(&compile, NULL, NULL);
        if (getenv("DEF_PHRASE_KEEP_C")) moved(c, form("%s/%s.c", folder, hash));
        else remove(c);
        if (!made) remove(made_here), fail(NULL, "the C of the hooks does not compile");
        if (!kept_as(made_here, object)) fail(NULL, "cannot keep %s", object);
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
    write_whole(latest, said.at, said.length);
    List names = names_in(folder); /* the others go, but not one another run may be starting now */
    for (size_t i = 0; i < names.length; i++) {
        const char *other = names.at[i], *path = form("%s/%s", folder, other);
        if (!strncmp(other, "compiler-", 9) && strcmp(other, name) && (!before.length || strcmp(other, before.at[0])) && age_of(path) > 600) remove(path);
    }
    start_again();
}
