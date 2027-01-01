/* The files the compiler works with (the runtime, what the C of hooks includes, its own objects,
 * KERNEL.md) are inside it (`packed`, which make writes: pack.c). They are put in the cache folder
 * when they are first needed, in `home-HASH/`, a folder of this compiler alone. */
#include "../inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *cache_folder(void) {
    const char *set = slashed(getenv("DEF_PHRASE_CACHE")), *xdg = slashed(getenv("XDG_CACHE_HOME")), *home = home_folder();
    const char *folder = set ? set : xdg ? form("%s/def-phrase", xdg) : home ? form("%s/.cache/def-phrase", home) : form("%s/def-phrase-cache", folder_for_a_while());
    make_folders(folder);
    return folder;
}
/* where they are, or will be */
const char *home_name(void) {
    const char *set = slashed(getenv("DEF_PHRASE_HOME"));
    return set ? set : built_home ? built_home : form("%s/home-%016llx", cache_folder(), hash_of(BUILD, HASH));
}
const char *kernel_home(void) {
    const char *home = home_name();
    static bool looked; /* once a run is enough */
    if (looked || getenv("DEF_PHRASE_HOME")) return home;
    looked = true;
    for (const Packed *file = packed; file->name; file++) {
        const char *path = form("%s/%s", home, file->name);
        if (is_there(path)) continue;
        make_folders(copy(path, strrchr(path, '/') - path));
        write_once(path, file->at, file->length);
    }
    return home;
}
