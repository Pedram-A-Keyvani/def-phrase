/* def-phrase: `run` and `build` translate a program to C and compile it with gcc. */
#include "def-phrase.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <limits.h>
#include <dirent.h>
#include <sys/time.h>

const char *kernel_home(void) { /* where src/ and runtime/ are */
    const char *set = getenv("DEF_PHRASE_HOME");
    if (set) return set;
    char path[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", path, sizeof path - 1);
    if (length <= 0) return ".";
    path[length] = 0;
    char *slash = strrchr(path, '/');
    if (slash) *slash = 0;
    return copy(path, strlen(path));
}
/* the C compiler: CC, else gcc, else cc (Termux, and systems where only clang is there) */
const char *c_compiler(void) {
    const char *set = getenv("CC"), *path = getenv("PATH");
    if (set && *set) return set;
    char *folders = copy(path ? path : "", strlen(path ? path : ""));
    for (char *folder = strtok(folders, ":"); folder; folder = strtok(NULL, ":"))
        if (*folder && !access(form("%s/gcc", folder), X_OK)) return "gcc";
    return "cc";
}
/* a folder for what is built and run once: in TMPDIR (Termux has no /tmp), else /tmp */
static char *temporary_folder(void) {
    const char *set = getenv("TMPDIR");
    char *folder = form("%s/def-phrase-XXXXXX", set && *set ? set : "/tmp");
    if (!mkdtemp(folder)) fail(NULL, "cannot make a temporary folder in %s: set TMPDIR to a folder you can write to", set && *set ? set : "/tmp");
    return folder;
}
static int wait_for(char **arguments) {
    pid_t child = fork();
    if (child < 0) fail(NULL, "cannot start %s", arguments[0]);
    if (!child) {
        execvp(arguments[0], arguments);
        fprintf(stderr, "cannot run %s\n", arguments[0]);
        _exit(127);
    }
    int status;
    if (waitpid(child, &status, 0) != child) return 1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128;
}
/* Some Intel processors run a loop at half speed when a jump crosses a 32-byte
 * boundary of the code. This asks the assembler to keep jumps clear of them. */
#if defined(__x86_64__) || defined(__i386__)
#define FASTER " -Wa,-mbranches-within-32B-boundaries"
#else
#define FASTER ""
#endif
static const char *flags_of(const char *flags) { return flags ? flags : "-O3 -flto=auto -falign-jumps=32 -falign-loops=32" FASTER; }

/* the C compiler as it is now: its file and when it changed, so a new one builds again */
static const char *compiler_stamp(void) {
    const char *name = c_compiler(), *path = getenv("PATH");
    char *folders = copy(path ? path : "", strlen(path ? path : ""));
    struct stat found;
    if (strchr(name, '/') && !stat(name, &found)) return form("%s %lld %lld", name, (long long)found.st_mtime, (long long)found.st_size);
    for (char *folder = strtok(folders, ":"); folder; folder = strtok(NULL, ":"))
        if (*folder && !stat(form("%s/%s", folder, name), &found)) return form("%s/%s %lld %lld", folder, name, (long long)found.st_mtime, (long long)found.st_size);
    return name;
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
    push(&arguments, NULL);
    return wait_for((char **)arguments.at);
}
/* The runtime, compiled once for these flags and kept: with -flto it is still optimized together
 * with the program when they are linked, so the app is the same as when both are compiled at once.
 * NULL when it cannot be kept: then dl.c is compiled with the program. */
static const char *runtime_object(const char *flags) {
    const char *folder = cache_folder(), *object = form("%s/runtime-%016llx.o", folder, made_with(flags));
    if (!access(object, R_OK)) return object;
    if (access(folder, W_OK)) return NULL;
    const char *temporary = form("%s.%d", object, (int)getpid());
    const char *files[] = {"-c", form("%s/runtime/dl.c", kernel_home()), "-o", temporary};
    if (compile(flags, files, 4) || rename(temporary, object)) { unlink(temporary); return NULL; }
    return object;
}
bool build_c(const char *c, const char *out, const char *flags) {
    const char *source = form("%s.c", out);
    FILE *file = fopen(source, "w");
    if (!file || fputs(c, file) < 0 || fclose(file)) fail(NULL, "cannot write %s", source);
    const char *runtime = runtime_object(flags);
    const char *files[] = {source, runtime ? runtime : form("%s/runtime/dl.c", kernel_home()), "-o", out, "-lm", "-pthread"};
    int status = compile(flags, files, 6);
    if (!getenv("DEF_PHRASE_KEEP_C")) unlink(source);
    return !status;
}
/* The app `run` builds, kept under a name made of its C and what it is built with, so running
 * it again unchanged starts at once. The 20 run last are kept. NULL when it cannot be kept. */
#define KEPT_APPS 20
static const char *kept_app(const char *c, const char *flags) {
    if (getenv("DEF_PHRASE_KEEP_C")) return NULL; /* the C is asked for: build it where it can be seen */
    const char *folder = cache_folder(), *app = form("%s/app-%016llx", folder, hash_of(c, made_with(flags)));
    if (access(folder, W_OK)) return NULL;
    if (!access(app, X_OK)) { utimes(app, NULL); return app; } /* used now: kept longest */
    const char *temporary = form("%s.%d", app, (int)getpid());
    if (!build_c(c, temporary, flags)) { unlink(temporary); fail(NULL, "%s could not compile the program", c_compiler()); }
    if (rename(temporary, app)) { unlink(temporary); return NULL; }
    DIR *dir = opendir(folder); /* the apps run longest ago go */
    List apps = {0};
    for (struct dirent *entry; dir && (entry = readdir(dir));)
        if (!strncmp(entry->d_name, "app-", 4) && !strchr(entry->d_name, '.')) push(&apps, form("%s/%s", folder, entry->d_name));
    if (dir) closedir(dir);
    while (apps.length > KEPT_APPS) {
        size_t oldest = 0;
        struct stat a, b;
        for (size_t i = 1; i < apps.length; i++)
            if (!stat(apps.at[i], &a) && !stat(apps.at[oldest], &b) && a.st_mtime < b.st_mtime) oldest = i;
        unlink(apps.at[oldest]);
        apps.at[oldest] = apps.at[--apps.length];
    }
    return app;
}

#ifndef DEF_PHRASE_VERSION
#define DEF_PHRASE_VERSION "unknown" /* built without make */
#endif

int main(int count, char **arguments) {
    bool json = count >= 3 && !strcmp(arguments[1], "problems") && !strcmp(arguments[2], "--json");
    if (json) arguments[2] = arguments[1], arguments++, count--; /* `problems --json PROGRAM` is `problems PROGRAM`, as JSON */
    if (count == 2 && (!strcmp(arguments[1], "--version") || !strcmp(arguments[1], "version")))
        return printf("def-phrase %s\n", DEF_PHRASE_VERSION) < 0;
    /* arguments: how many words the command takes with its name; `optional` means PROGRAM may be left out,
     * and then it is the package in the current folder */
    static const struct { const char *name; int arguments; bool optional; const char *usage; } commands[] = {
        {"run", 3, true, "run [PROGRAM]"}, {"build", 4, false, "build PROGRAM OUTPUT"}, {"c", 3, true, "c [PROGRAM]"}, {"kinds", 3, true, "kinds [PROGRAM]"},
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
        const char *app = given ? arguments[count - 1] : ".", *path = app;
        reading_only = bodies_to_write = true;
        report_problems(false, false);
        if (!given || S_ISDIR(at.st_mode)) {
            const char *start = start_of(app);
            if (!start) fail(NULL, "%s/package.txt has no `start FILE` line: add one, or say which file to use", app);
            path = form("%s/%s", app, start);
        }
        Program *program = load(path, app);
        Hook hook = {.program = program};
        hook.args[0] = arguments[1];
        for (int i = 2, n = 1; i < count - given && n < 8; i++, n++) hook.args[n] = arguments[i];
        if (program->command) program->command(&hook);
        if (!program->command || hook.declined)
            fail(NULL, "there is no command `def-phrase %s`: %s", arguments[1], program->language ? form("the language %s reads this program with has none", program->language) : "this program uses no language that reads its lines");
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
    const char *app = left_out ? "." : arguments[2], *path = app;
    struct stat found;
    bool package = !stat(path, &found) && S_ISDIR(found.st_mode); /* a folder means the package in it */
    const char *command = arguments[1];
    static const char *const READING[] = {"problems", "words"};
    for (size_t i = 0; i < sizeof READING / sizeof *READING; i++) reading_only |= !strcmp(command, READING[i]);
    report_problems(!strcmp(command, "problems"), json);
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
        if (!strcmp(command, "add")) add_package(folder, app, arguments[3], named ? arguments[5] : NULL);
        else if (!strcmp(command, "remove")) remove_package(folder, app, arguments[3]);
        else if (!strcmp(command, "install")) install_packages(folder, app);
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
    const char *c = translate(program);
    if (!strcmp(arguments[1], "c")) return fputs(c, stdout) < 0;
    if (!strcmp(arguments[1], "build")) {
        const char *out = count > 3 ? arguments[3] : "program";
        if (!build_c(c, out, getenv("DEF_PHRASE_CFLAGS"))) fail(NULL, "%s could not compile the program", c_compiler());
        return 0;
    }
    const char *kept = kept_app(c, getenv("DEF_PHRASE_CFLAGS"));
    if (kept) {
        char *run[] = {(char *)kept, NULL};
        return wait_for(run);
    }
    char *folder = temporary_folder();
    const char *out = form("%s/program", folder);
    int status = 1;
    if (build_c(c, out, getenv("DEF_PHRASE_CFLAGS"))) {
        char *run[] = {(char *)out, NULL};
        status = wait_for(run);
        unlink(out);
    }
    if (!getenv("DEF_PHRASE_KEEP_C")) rmdir(folder);
    return status;
}
