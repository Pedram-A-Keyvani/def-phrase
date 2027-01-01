/* Programs that are kept: one is under a name made of its C and what it is built with, `KIND-NUMBER`, so running it again unchanged
 * starts at once. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "making.h"
#include "../load/texts.h"

enum { LAST_MINUTE = 60 }; /* in seconds: another run of the compiler may be about to start one that was used in it */

/* ---- those run longest ago go */
static bool is_being_made(const char *name) { return !same(name, program_file(copy(name, strcspn(name, ".")))); }
static List programs_of(const char *folder, const char *kind) {
    const char *start = form("%s-", kind);
    const size_t length = strlen(start);
    List programs = {0}, names = names_in(folder);
    each(const char, name, &names) if (!strncmp(name, start, length) && !is_being_made(name)) push(&programs, form("%s/%s", folder, name));
    return programs;
}
static size_t oldest_of(const List *programs) {
    size_t oldest = 0;
    for (size_t i = 1; i < programs->length; i++) if (age_of(programs->at[i]) > age_of(programs->at[oldest])) oldest = i;
    return oldest;
}
static void keep_last(const char *folder, const char *kind, size_t most) {
    List programs = programs_of(folder, kind);
    while (programs.length > most) {
        const size_t oldest = oldest_of(&programs);
        if (age_of(programs.at[oldest]) <= LAST_MINUTE) return;
        remove(programs.at[oldest]);
        programs.at[oldest] = programs.at[--programs.length];
    }
}

/* ---- one is found, or built */
/* NULL when it cannot be kept; when it does not compile, WRONG is said of the line WHERE. The MOST run last of each KIND are kept */
const char *kept_program(const char *kind, size_t most, const char *c, const char *flags, const Line *where, const char *wrong) {
    if (getenv("DEF_PHRASE_KEEP_C")) return NULL; /* the C is asked for: build it where it can be seen */
    const char *folder = cache_folder(), *app = program_file(form("%s/%s-%016llx", folder, kind, hash_of(c, made_with(flags))));
    if (access(folder, W_OK)) return NULL;
    if (used_now(app)) return app;

    const char *mine = own(app);
    if (!build_c(c, mine, flags)) remove(mine), fail(where, "%s", wrong);
    if (!kept_as(mine, app)) return NULL;
    keep_last(folder, kind, most);
    return app;
}
