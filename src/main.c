/* def-phrase: `run` and `build` translate a program to C and compile it with gcc. */
#include "inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* A C compiler may come with this one, in a folder beside it: the download for Windows has one, and `make package` was told
 * where its programs are (BESIDE). It is taken before any other, as they were tried together, unless CC says which. Its
 * programs find what they need in PATH. */
#ifndef BESIDE
#define BESIDE ""
#endif
static void with_its_c_compiler(const char *itself) {
    const char *set = getenv("CC");
    const char *me = found_program(itself), *file = real_path(me ? me : program_file(itself));
    if (!*BESIDE || (set && *set) || !file || !strrchr(file, '/')) return;
    const char *folder = form("%.*s/%s", (int)(strrchr(file, '/') - file), file, BESIDE), *compiler = program_file(form("%s/gcc", folder));
    if (!is_there(compiler)) return;
    environment("CC", compiler);
    first_in_path(folder);
}
/* the C compiler: CC, else gcc, else cc (Termux, and systems where only clang is there) */
const char *c_compiler(void) {
    const char *set = getenv("CC");
    if (set && *set) return set;
    if (!found_program("gcc") && !found_program("cc"))
        fail(NULL, "def-phrase needs a C compiler, and finds none here: install gcc or clang (https://github.com/Pedram-A-Keyvani/def-phrase#install says how), or set CC to yours");
    return found_program("gcc") ? "gcc" : "cc";
}
/* gcc before 10 builds the parts of an app at once with `make`, and stops when there is none; later ones do it alone */
static const char *needs_make(void) { return found_program("make") ? "" : ": a gcc older than 10 needs `make` too, so install it, or a newer gcc"; }
/* a folder for what is built and run once */
const char *temporary_folder(void) {
    const char *in = folder_for_a_while(), *folder = new_folder(form("%s/def-phrase-", in));
    if (!folder) fail(NULL, "cannot make a temporary folder in %s: set TMPDIR to a folder you can write to", in);
    return folder;
}
/* Some Intel processors run a loop at half speed when a jump crosses a 32-byte
 * boundary of the code. This asks the assembler to keep jumps clear of them. */
#if defined(__x86_64__) || defined(__i386__)
#define FASTER " -Wa,-mbranches-within-32B-boundaries"
#else
#define FASTER ""
#endif
/* An app for Windows has all it needs inside it, so that it runs where no C compiler is. */
#ifdef _WIN32
#define ALONE " -static"
#else
#define ALONE ""
#endif
/* Where a function starts can make the same code an eighth slower: each starts where 32 bytes do, as its loops do. */
static const char *flags_of(const char *flags) { return flags ? flags : "-O3 -flto=auto -falign-functions=32 -falign-jumps=32 -falign-loops=32" FASTER ALONE; }

/* the C compiler as it is now: its file and when it changed, so a new one builds again */
static const char *compiler_stamp(void) {
    const char *name = c_compiler(), *file = found_program(name);
    struct stat found;
    return file && !stat(file, &found) ? form("%s %lld %lld", file, (long long)found.st_mtime, (long long)found.st_size) : name;
}
/* what a build is made of besides the program's C: the C compiler, its flags and the runtime */
static unsigned long long made_with(const char *flags) {
    const char *runtime = form("%s/runtime", kernel_home());
    unsigned long long hash = hash_of(flags_of(flags), hash_of(compiler_stamp(), HASH));
    return hash_of(contents(form("%s/dl.h", runtime)), hash_of(contents(form("%s/dl.c", runtime)), hash));
}
/* the C compiler, with the flags, on these files */
static int compile(const char *flags, const char **files, size_t count) {
    List arguments = {0};
    push(&arguments, (void *)c_compiler());
    const char *chosen = flags_of(flags);
    char *words = copy(chosen, strlen(chosen));
    for (char *word = strtok(words, " "); word; word = strtok(NULL, " ")) push(&arguments, word);
    const char *fixed[] = {"-std=gnu17", "-D_GNU_SOURCE", "-w", "-I", form("%s/runtime", kernel_home())};
    for (size_t i = 0; i < sizeof fixed / sizeof *fixed; i++) push(&arguments, (void *)fixed[i]);
    for (size_t i = 0; i < count; i++) push(&arguments, (void *)files[i]);
    return start(&arguments, NULL, NULL);
}
/* The runtime, compiled once for these flags and kept: with -flto it is still optimized together
 * with the program when they are linked, so the app is the same as when both are compiled at once.
 * NULL when it cannot be kept: then dl.c is compiled with the program. */
static const char *runtime_object(const char *flags) {
    const char *folder = cache_folder(), *object = form("%s/runtime-%016llx.o", folder, made_with(flags));
    if (is_there(object)) return object;
    if (access(folder, W_OK)) return NULL;
    const char *temporary = own(object);
    /* the seed makes it the same each time: another run may put its own in the place of one being linked */
    const char *files[] = {"-frandom-seed=runtime", "-c", form("%s/runtime/dl.c", kernel_home()), "-o", temporary};
    if (compile(flags, files, 5) || !kept_as(temporary, object)) { remove(temporary); return NULL; }
    return object;
}
bool build_c(const char *c, const char *out, const char *flags) {
    const char *source = form("%s.c", out);
    FILE *file = fopen(source, "wb");
    if (!file || fputs(c, file) < 0 || fclose(file)) fail(NULL, "cannot write %s", source);
    bool at_once = flags && !strcmp(flags, "-O0"); /* C that is built in a hurry: the runtime, which is kept, need not be */
    const char *runtime = runtime_object(at_once ? "-O2" : flags);
    List files = {0};
    const char *always[] = {source, runtime ? runtime : form("%s/runtime/dl.c", kernel_home()), "-o", out, "-lm", "-pthread", network_library()};
    for (size_t i = 0; i < sizeof always / sizeof *always && always[i]; i++) push(&files, (void *)always[i]);
    size_t mark = strlen(LINKS_WITH); /* the first line of the C says what else it is linked with */
    if (!strncmp(c, LINKS_WITH, mark)) {
        char *names = copy(c + mark, strcspn(c + mark, "*"));
        for (char *one = strtok(names, " "); one; one = strtok(NULL, " ")) push(&files, (void *)form("-l%s", one));
    }
    int status = compile(flags, (const char **)files.at, files.length);
    if (!getenv("DEF_PHRASE_KEEP_C")) remove(source);
    return !status;
}
/* A program built from C to be run here, kept under a name made of its C and what it is built with, so running it
 * again unchanged starts at once. Of each KIND, the MOST run last are kept, and any run in
 * the last minute: another run of the compiler may be about to start it. NULL when it cannot be kept; when it does
 * not compile, WRONG is said of the line WHERE. */
const char *kept_program(const char *kind, size_t most, const char *c, const char *flags, const Line *where, const char *wrong) {
    if (getenv("DEF_PHRASE_KEEP_C")) return NULL; /* the C is asked for: build it where it can be seen */
    const char *folder = cache_folder(), *app = program_file(form("%s/%s-%016llx", folder, kind, hash_of(c, made_with(flags))));
    if (access(folder, W_OK)) return NULL;
    if (used_now(app)) return app; /* kept longest */
    const char *temporary = own(app);
    if (!build_c(c, temporary, flags)) { remove(temporary); fail(where, "%s", wrong); }
    if (!kept_as(temporary, app)) return NULL;
    const char *start = form("%s-", kind);
    List names = names_in(folder), apps = {0}; /* those run longest ago go */
    for (size_t i = 0; i < names.length; i++) {
        const char *name = names.at[i], *whole = program_file(copy(name, strcspn(name, "."))); /* not one being made */
        if (!strncmp(name, start, strlen(start)) && !strcmp(name, whole)) push(&apps, form("%s/%s", folder, name));
    }
    while (apps.length > most) {
        size_t oldest = 0;
        struct stat a, b;
        for (size_t i = 1; i < apps.length; i++)
            if (!stat(apps.at[i], &a) && !stat(apps.at[oldest], &b) && a.st_mtime < b.st_mtime) oldest = i;
        if (age_of(apps.at[oldest]) <= 60) break;
        remove(apps.at[oldest]);
        apps.at[oldest] = apps.at[--apps.length];
    }
    return app;
}

int main(int count, char **arguments) {
    system_ready();
    with_its_c_compiler(arguments[0]);
    done_by_latest(&count, &arguments); /* by the compiler that has the libraries' hooks */
    bool json = count >= 3 && !strcmp(arguments[1], "problems") && !strcmp(arguments[2], "--json");
    if (json) arguments[2] = arguments[1], arguments++, count--; /* `problems --json PROGRAM` is `problems PROGRAM`, as JSON */
    if (count == 2 && (!strcmp(arguments[1], "--version") || !strcmp(arguments[1], "version")))
        return printf("def-phrase %s\n", DEF_PHRASE_VERSION) < 0;
    /* arguments: how many words the command takes with its name; `optional` means PROGRAM may be left out,
     * and then it is the package in the current folder */
    static const struct { const char *name; int arguments; bool optional; const char *usage; } commands[] = {
        {"run", 3, true, "run [PROGRAM]"}, {"build", 4, false, "build PROGRAM OUTPUT"}, {"c", 3, true, "c [PROGRAM]"}, {"kinds", 3, true, "kinds [PROGRAM]"}, {"proofs", 3, true, "proofs [PROGRAM]"},
        {"words", 3, true, "words [PROGRAM]"}, {"problems", 3, true, "problems [--json] [PROGRAM]"}, {"new", 3, false, "new FOLDER"}, {"add", 4, false, "add PROGRAM PACKAGE[@VERSION] [--as NAME]"},
        {"remove", 4, false, "remove PROGRAM PACKAGE"}, {"install", 3, true, "install [PROGRAM]"}, {"list", 3, true, "list [PROGRAM]"}};
    size_t chosen = sizeof commands / sizeof *commands;
    for (size_t i = 0; count > 1 && i < chosen; i++)
        if (!strcmp(arguments[1], commands[i].name)) chosen = i;
    bool known = chosen < sizeof commands / sizeof *commands;
    /* a command the kernel does not know is the language's: `def-phrase COMMAND [WORDS...] [PROGRAM]`,
     * the program last when there is one */
    if (!known && count >= 2 && arguments[1][0] != '-') {
        struct stat at;
        bool given = count >= 3 && !stat(arguments[count - 1], &at);
        const char *app = given ? slashed(arguments[count - 1]) : ".", *path = app;
        reading_only = bodies_to_write = true;
        tell_problems_to(A_PERSON);
        if (!given || S_ISDIR(at.st_mode)) {
            const char *start = start_of(app);
            if (!start) fail(NULL, "%s/package.txt has no `start FILE` line: add one, or say which file to use", app);
            path = form("%s/%s", app, start);
        }
        Program *program = load(path, app);
        Hook hook = {.program = program};
        hook.args[0] = arguments[1];
        for (int i = 2, n = 1; i < count - given && n < 8; i++, n++) hook.args[n] = arguments[i];
        each(Command, command, &program->told_commands) {
            if (same_text(command->name, arguments[1])) return run_command(command, program, hook.args);
        }
        hook.declined = true;
        for (size_t i = 0; hook.declined && i < program->commands.length; i++)
            hook.declined = false, ((HookFunction)program->commands.at[i])(&hook);
        if (hook.declined)
            fail(NULL, "there is no command `def-phrase %s`: %s", arguments[1], program->language ? form("the language %s, which reads this program, has none, nor has another it uses", program->language) : "this program uses no language that reads its lines");
        return fflush(stdout) != 0 || hook.status;
    }
    bool tabs = known && !strcmp(commands[chosen].name, "words") && count >= 3 && !strcmp(arguments[count - 1], "--tabs");
    bool named = known && !strcmp(commands[chosen].name, "add") && count == 6 && !strcmp(arguments[4], "--as");
    bool left_out = known && commands[chosen].optional && (count == commands[chosen].arguments - 1 || (tabs && count == 3));
    if (!known || (count != commands[chosen].arguments && !tabs && !left_out && !named)) {
        fputs("usage:", stderr);
        for (size_t i = 0; i < sizeof commands / sizeof *commands; i++) fprintf(stderr, "%s def-phrase %s\n", i ? "      " : "", commands[i].usage);
        fputs("       def-phrase help [PROGRAM]      the commands of the language the program is written in\n"
              "       def-phrase COMMAND [PROGRAM]   one of them\n", stderr);
        fputs("       def-phrase --version\n", stderr);
        return 2;
    }
    const char *app = left_out ? "." : slashed(arguments[2]), *path = app;
    struct stat found;
    bool package = !stat(path, &found) && S_ISDIR(found.st_mode); /* a folder means the package in it */
    const char *command = arguments[1];
    static const char *const READING[] = {"problems", "words"};
    for (size_t i = 0; i < sizeof READING / sizeof *READING; i++) reading_only |= !strcmp(command, READING[i]);
    tell_problems_to(strcmp(command, "problems") ? A_PERSON : json ? A_TOOL_OF_JSON : A_TOOL);
    if (package && strcmp(command, "new") && strcmp(command, "add") && strcmp(command, "remove") && strcmp(command, "install") && strcmp(command, "list")) {
        const char *start = start_of(app);
        if (!start) fail(NULL, "%s/package.txt has no `start FILE` line: add one, or say which file to use", app);
        path = form("%s/%s", app, start);
    } else if (package) path = form("%s/package.txt", app);
    if (!strcmp(command, "new")) {
        new_package(app, app);
        printf("next: `def-phrase run %s` runs it, and `def-phrase help %s` lists what its language can do\n", app, app);
        return fflush(stdout) != 0;
    }
    if (!strcmp(command, "add") || !strcmp(command, "remove") || !strcmp(command, "install") || !strcmp(command, "list")) {
        const char *folder = app_folder(path);
        if (!strcmp(command, "add")) add_package(folder, arguments[3], named ? arguments[5] : NULL);
        else if (!strcmp(command, "remove")) remove_package(folder, arguments[3]);
        else if (!strcmp(command, "install")) install_packages(folder);
        else list_packages(folder);
        return fflush(stdout) != 0;
    }
    Program *program = load(path, app);
    if (!strcmp(arguments[1], "words")) {
        list_words(program, count > 3 && !strcmp(arguments[3], "--tabs"));
        return fflush(stdout) != 0;
    }
    if (!strcmp(arguments[1], "problems")) {
        work_out(program); /* reads every line and works out its kinds: an error is printed as a record */
        if (json) fputs("[]\n", stdout); /* none */
        return fflush(stdout) != 0;
    }
    if (!strcmp(arguments[1], "kinds")) return fputs(report(work_out(program)), stdout) < 0;
    size_t left;
    if (!strcmp(arguments[1], "proofs")) {
        prove_all(work_out(program));
        return fputs(report_proofs(program, &left), stdout) < 0;
    }
    const char *c = translate(program);
    if (!strcmp(arguments[1], "c")) return fputs(c, stdout) < 0;
    const char *proofs = report_proofs(program, &left);
    if (!strcmp(arguments[1], "build")) {
        if (left) return fputs(proofs, stderr), fprintf(stderr, "a program is built when all of it is proven; `def-phrase run %s` runs it as it is\n", path), 1;
        const char *out = count > 3 ? arguments[3] : "program";
        if (!build_c(c, out, getenv("DEF_PHRASE_CFLAGS"))) fail(NULL, "%s could not compile the program%s", c_compiler(), needs_make());
        return 0;
    }
    if (left) fprintf(stderr, "not proven: %zu, as `def-phrase proofs %s` shows\n", left, path), fflush(stderr);
    const char *kept = kept_program("app", 20, c, getenv("DEF_PHRASE_CFLAGS"), NULL, form("%s could not compile the program%s", c_compiler(), needs_make()));
    if (kept) {
        List run = {0};
        push(&run, (void *)kept);
        become(&run);
    }
    const char *folder = temporary_folder();
    const char *out = program_file(form("%s/program", folder));
    int status = 1;
    if (build_c(c, out, getenv("DEF_PHRASE_CFLAGS"))) {
        List run = {0};
        push(&run, (void *)out);
        status = start(&run, NULL, NULL);
        remove(out);
    }
    if (!getenv("DEF_PHRASE_KEEP_C")) rmdir(folder);
    return status;
}
