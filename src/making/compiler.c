/* The C compiler: CC, else the one that came with this, else gcc, else cc (Termux, and systems where only clang is there). */
#include <stdlib.h>
#include <sys/stat.h>
#include "compiler.h"
#include "../load/texts.h"

static const char *set_by_person(void) {
    const char *set = getenv("CC");
    return set && *set ? set : NULL;
}

/* ---- the one in a folder beside this compiler
 * The download for Windows has one, and `make package` was told where its programs are (BESIDE). It is taken before any other, as
 * they were tried together. Its programs find what they need in PATH. */
#ifndef BESIDE
#define BESIDE ""
#endif
void with_its_c_compiler(const char *itself) {
    if (!*BESIDE || set_by_person()) return;
    const char *found = found_program(itself), *file = real_path(found ? found : program_file(itself));
    if (!file || !strchr(file, '/')) return;
    const char *folder = form("%s/%s", folder_of(file), BESIDE), *compiler = program_file(form("%s/gcc", folder));
    if (!is_there(compiler)) return;
    environment("CC", compiler);
    first_in_path(folder);
}

/* ---- any */
const char *c_compiler(void) {
    if (set_by_person()) return set_by_person();
    if (found_program("gcc")) return "gcc";
    if (!found_program("cc"))
        fail(NULL, "def-phrase needs a C compiler, and finds none here: install gcc or clang (https://github.com/Pedram-A-Keyvani/def-phrase#install says how), or set CC to yours");
    return "cc";
}
const char *compiler_stamp(void) { /* its file, and when it changed */
    const char *name = c_compiler(), *file = found_program(name);
    struct stat found;
    if (!file || stat(file, &found)) return name;
    return form("%s %lld %lld", file, (long long)found.st_mtime, (long long)found.st_size);
}
/* gcc before 10 builds the parts of an app at once with `make`, and stops when there is none; later ones do it alone */
const char *needs_make(void) { return found_program("make") ? "" : ": a gcc older than 10 needs `make` too, so install it, or a newer gcc"; }
