/* Packages. What a program uses comes from a git repository, called a book here: a folder of chapters, each a folder of its own with
 * versions of its own, or one package as a whole.
 *
 *     package.txt says what the app takes, and package.sum the version of everything that brings in     manifest.c, edits.c
 *     a book is copied from where it is, and each version of a chapter kept once                        books.c, kept.c
 *     a chapter needs what the `resources` of its files name                                            uses.c
 *     of the versions asked for, the highest is used                                                    choose.c
 *     a program is built with those, and a file sees what its package lists                             built.c
 *
 * Here are the commands. Only `new`, `add`, `remove` and `install` fetch anything; compiling never does. */
#include <stdio.h>
#include "books.h"
#include "choose.h"
#include "edits.h"
#include "kept.h"
#include "uses.h"

void built_remembers(void); /* built.c */
void packages_remember(void) { books_remember(), kept_remembers(), built_remembers(); }

/* ---- install */
void install_packages(const char *folder) {
    choose_versions(folder, contents(app_manifest(folder, HAS_ONE).file));
    size_t count = sum_of(folder).length;
    printf("%zu package%s\n", count, count == 1 ? "" : "s");
}

/* ---- add and remove */
/* `lib/random`, or `github.com/someone/words/random`, of a book the app has; NULL for any other */
static Need *need_of_known_book(const Manifest *m, const char *what) {
    each(const Book, book, &m->books) {
        const char *by_name = after_name(what, book->name), *chapter = by_name ? by_name : after_name(what, book->address);
        if (!chapter) continue;
        if (is_here(book->address)) fail(NULL, "%s is the folder %s: its chapters are there, with nothing to add or remove", book->name, book->address);
        return needed(book->address, chapter, NULL, book->name);
    }
    return NULL;
}
/* where an address stops being the repository and is a chapter in it, git says: the longest one there is */
static Need *need_of_new_book(const char *address) {
    for (const char *book = address; strchr(book, '/'); book = folder_of(book))
        if (is_book(book)) return needed(book, after_name(address, book), NULL, NULL);
    return needed(address, "", NULL, NULL);
}
static void name_is_free(const Manifest *m, const char *name, const Need *need) {
    if (!is_package_name(name)) fail(NULL, "%s is not a name for a package: use letters, digits, - and _ (and not kernel)", name);
    each(const Book, book, &m->books)
        if (same(book->name, name) && !same(book->address, need->book)) fail(NULL, "%s is the name of %s already: choose another with `--as NAME`", name, book->address);
}
void add_package(const char *folder, const char *what, const char *alias) {
    const Manifest m = app_manifest(folder, HAS_ONE);
    const char *at = strchr(what, '@'), *address = at ? copy(what, at - what) : what, *version = at ? at + 1 : NULL;
    if (!is_address(address)) fail(NULL, "%s is not a package address, like github.com/someone/shapes, or a chapter of a book listed in package.txt, like lib/random", address);
    if (version && !is_version(version)) fail(NULL, "%s is not a version, like v1.2.0", version);

    Need *need = need_of_known_book(&m, address);
    if (!need) need = need_of_new_book(address);
    need->version = version ? version : latest(need->book, need->chapter);
    const char *name = need->name ? need->name : alias ? alias : short_name(need->book); /* a book that is there already keeps its name */
    name_is_free(&m, name, need);

    choose_versions(folder, with_need(&m, contents(m.file), need, name));
    printf("%s %s\nNote: a package can run C on this machine while your app compiles. Add only what you trust.\n", address_of(need), need->version);
}
void remove_package(const char *folder, const char *what) {
    const Manifest m = app_manifest(folder, HAS_ONE);
    const Need *need = need_of_known_book(&m, what);
    if (!need || !found_in(&m.needs, need)) fail(NULL, "%s needs no %s", m.file, what);
    choose_versions(folder, without_need(&m, contents(m.file), need));
    printf("removed %s\n", what);
}

/* ---- new: an app starts as the chapter `starter` of its library says: with the program in `story.txt`, and the chapters that uses,
 * each at its latest version */
static const char *called_in(const char *story, const List *names) { /* `lib`, of `lib/console` */
    each(const char, used, names) {
        const char *slash = strchr(used, '/');
        if (slash) return copy(used, slash - used);
    }
    fail(NULL, "%s uses no chapter of its library under `resources`, so a new app cannot start with it", story);
}
static const char *starter_text(const char *file, const char *name, const char *story, const char *library) {
    const List names = names_used_by(story);
    const char *called = called_in(story, &names), *text = form("start %s.def\n\n%s from %s\n", name, called, library);
    each(const char, used, &names) {
        const char *chapter = after_name(used, called);
        if (!chapter) continue;
        const Manifest m = manifest_from(file, text);
        text = with_need(&m, text, needed(library, chapter, latest(library, chapter), NULL), called);
    }
    return text;
}
static const char *name_of_app(const char *folder) {
    const char *last = last_name(folder), *name = *last ? last : folder;
    if (!is_package_file(form("%s.def", name))) fail(NULL, "%s is not a name for an app: use letters, digits, - and _", name);
    return name;
}
void new_package(const char *folder, const char *library) {
    const char *name = name_of_app(folder), *file = form("%s/package.txt", folder), *program = form("%s/%s.def", folder, name);
    if (!library) fail(NULL, "say which library it is written with: `def-phrase new %s from ADDRESS`, where ADDRESS is a git repository, like github.com/someone/words", folder);
    if (!is_address(library)) fail(NULL, "%s is not the address of a library, like github.com/someone/words", library);
    if (is_there(file)) fail(NULL, "%s is there already", file);

    const Need *starter = needed(library, "starter", latest(library, "starter"), NULL);
    const char *story = form("%s/starter/story.txt", fetch(starter));
    make_folders(folder);
    if (!is_there(program)) write_file(program, contents(story));
    choose_versions(folder, starter_text(file, name, story, library));
}
