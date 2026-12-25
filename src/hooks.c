/* The C of a library's hooks becomes a shared library, compiled once and kept in a cache
 * folder under a name made from the C itself, so a library whose hooks have not changed
 * costs one dlopen. */
#include "def-phrase.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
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
void *plugin_open(const char *source, const char *include) {
    const char *home = kernel_home();
    /* the name covers the C, what it includes and the header it is written against, so a changed kernel compiles again */
    unsigned long long hash = included(source, include, hash_of(contents(form("%s/src/def-phrase.h", home)), hash_of(source, HASH)), 0);
    const char *folder = cache_folder(), *library = form("%s/plugin-%016llx.so", folder, hash);
    if (access(library, R_OK)) {
        /* the C and the library are this process's own until they are whole: another may compile the same now */
        const char *temporary = form("%s.%d", library, (int)getpid()), *c = form("%s.c", temporary);
        FILE *file = fopen(c, "w");
        if (!file || fputs(source, file) < 0 || fclose(file)) fail(NULL, "cannot write %s", c);
        char *arguments[] = {(char *)c_compiler(), "-std=gnu17", "-D_GNU_SOURCE", "-O1", "-w", "-shared", "-fPIC", "-I", (char *)form("%s/src", home), "-I", (char *)include, (char *)c, "-o", (char *)temporary, NULL};
        pid_t child = fork();
        if (child < 0) fail(NULL, "cannot start the C compiler");
        if (!child) { execvp(arguments[0], arguments); _exit(127); }
        int status;
        bool made = waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status);
        if (getenv("DEF_PHRASE_KEEP_C")) rename(c, form("%s/plugin-%016llx.c", folder, hash));
        else unlink(c);
        if (!made) unlink(temporary), fail(NULL, "the C of the hooks does not compile");
        if (rename(temporary, library)) fail(NULL, "cannot keep %s", library);
    }
    void *plugin = dlopen(library, RTLD_NOW | RTLD_LOCAL);
    if (!plugin) fail(NULL, "cannot load the hooks: %s", dlerror());
    return plugin;
}
void *plugin_function(void *plugin, const char *name) { return dlsym(plugin, name); }
