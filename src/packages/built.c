/* What a program is built with: the app's own package first, and each package and chapter it takes. It is read from package.txt and
 * package.sum, and nothing is fetched.
 *
 * A package sees only what its package.txt lists, by the names it gives there, and a chapter the others of its book. The rest of a
 * book that the app uses came with it: it is on the shelf, to be found and named in a message, and not to be used. A line of
 * package.txt, with a version, is what says that. */
#include <stdio.h>
#include "kept.h"
#include "manifest.h"
#include "uses.h"

static List built; /* of Package */
static const char *built_for; /* the folder of the app */
bool reading_only; /* a file is read, and no app is made: a folder with no package.txt is a package that needs nothing */
void built_remembers(void) { remember(&built, sizeof built), remember(&built_for, sizeof built_for); }

const Package *app_package(void) { return built.length ? built.at[0] : NULL; }
List package_list(void) { return built; }
static List others(void) { /* all but the app's own */
    List rest = {0};
    for (size_t i = 1; i < built.length; i++) push(&rest, built.at[i]);
    return rest;
}

/* ---- what there is */
typedef enum { TO_USE, ON_THE_SHELF } Use;
static const Package *package_called(const char *book, const char *chapter) {
    const Package *app = app_package();
    each(const Package, package, &built) if (package != app && same(package->book, book) && same(package->chapter, chapter)) return package;
    return NULL;
}
static void add_package_in(const char *folder, const Need *need, Use use) {
    const char *whole = real_path(folder);
    if (!whole || package_called(need->book, need->chapter)) return;
    Package *package = take(sizeof *package);
    *package = (Package){.path = address_of(need), .book = need->book, .chapter = need->chapter, .version = need->version, .folder = whole, .shelf = use == ON_THE_SHELF};
    push(&built, package);
}
static void add_chapters_in(const char *folder, const char *book, Use use) {
    const List names = names_in(folder);
    each(const char, name, &names) {
        const char *chapter = form("%s/%s", folder, name);
        if (*name != '.' && is_folder(chapter) && is_chapter(chapter)) add_package_in(chapter, needed(book, name, "", NULL), use);
    }
}
static void add_app(const char *folder) {
    Package *app = take(sizeof *app);
    const char *whole = real_path(folder);
    *app = (Package){.path = last_name(whole), .book = "", .chapter = "", .version = "", .folder = whole};
    push(&built, app);
}
/* a book that `replace` puts a folder in place of */
static void add_replaced(const char *folder, const Manifest *m, const Replace *replace) {
    const char *there = folder_instead(folder, replace);
    if (!real_path(there)) fail(NULL, "%s: `replace %s => %s`: there is no folder %s", m->file, replace->book, replace->folder, there);
    bool whole = false;
    each(const Need, need, &m->needs) {
        if (!same(need->book, replace->book)) continue;
        const char *chapter = folder_in(there, need->chapter);
        if (!is_folder(chapter)) fail(NULL, "%s: %s has no chapter %s", m->file, there, need->chapter);
        add_package_in(chapter, needed(need->book, need->chapter, "", NULL), TO_USE);
        whole |= !*need->chapter;
    }
    if (whole) return;
    if (has_defs(there)) add_package_in(there, needed(replace->book, "", "", NULL), ON_THE_SHELF);
    add_chapters_in(there, replace->book, ON_THE_SHELF);
}
static _Noreturn void fail_not_installed(const Need *need) {
    fail(NULL, "%s %s is not installed: run `def-phrase install %s` to fetch it", address_of(need), need->version, built_for);
}
static void add_installed(const Manifest *m, const List *sum) {
    each(const Need, need, sum) {
        if (replacement(m, need->book)) continue; /* it is only its folder */
        if (!is_folder(kept(need))) fail_not_installed(need);
        add_package_in(folder_in(kept(need), need->chapter), need, TO_USE);
    }
}
static void add_shelves(const Manifest *m, const List *sum) {
    each(const Need, need, &m->needs) {
        const Need *installed = *need->chapter && !replacement(m, need->book) ? found_in(sum, need) : NULL;
        if (installed) add_chapters_in(kept(installed), need->book, ON_THE_SHELF);
    }
}

/* ---- who sees what */
typedef enum { ALL_ARE_THERE, SOME_MAY_NOT_BE } Listed; /* a chapter may use only some of what its book's package.txt lists */
static void may_use(Package *package, const char *name, const Package *used) {
    push(&package->needs, (void *)used), push(&package->names, (void *)name);
}
static void may_use_listed(Package *package, const Manifest *m, Listed listed) {
    package->books = m->books;
    each(const Need, need, &m->needs) {
        const Package *used = package_called(need->book, need->chapter);
        if (used) may_use(package, need->name, used);
        else if (listed == ALL_ARE_THERE) fail_not_installed(need);
    }
}
static void app_may_use(Package *app, const Manifest *m, const List *packages) {
    may_use_listed(app, m, ALL_ARE_THERE);
    each(const Book, book, &m->books) {
        if (!is_here(book->address)) continue;
        each(const Package, chapter, packages)
            if (same(chapter->book, book->address)) may_use(app, form("%s/%s", book->name, chapter->chapter), chapter);
    }
}
static const char *book_folder(const Package *package) {
    size_t chapter = strlen(package->chapter);
    return chapter ? copy(package->folder, strlen(package->folder) - chapter - 1) : package->folder;
}
static void package_may_use(Package *package, const List *packages) {
    const Manifest m = package_manifest(book_folder(package));
    bool chapter = *package->chapter;
    may_use_listed(package, &m, chapter || package->shelf ? SOME_MAY_NOT_BE : ALL_ARE_THERE);
    if (!chapter) return;
    each(const Package, other, packages) /* the chapters beside it, by their own names */
        if (other != package && *other->chapter && same(other->book, package->book)) may_use(package, other->chapter, other);
}

void use_packages(const char *folder) {
    if (built_for) return;
    built_for = folder;
    const Manifest m = app_manifest(folder, reading_only ? MAY_HAVE_NONE : HAS_ONE);
    const List sum = sum_of(folder);

    add_app(folder);
    each(const Replace, replace, &m.replaces) add_replaced(folder, &m, replace);
    each(const Book, book, &m.books) if (is_here(book->address)) add_chapters_in(folder_here(folder, &m, book), book->address, TO_USE);
    add_installed(&m, &sum);
    add_shelves(&m, &sum);

    const List packages = others();
    app_may_use(built.at[0], &m, &packages);
    each(Package, package, &packages) package_may_use(package, &packages);
}
/* the same for another folder than the app's, as if it were the first */
void use_other_packages(const char *folder) { built_for = NULL, built = (List){0}, use_packages(folder); }

/* ---- asking */
/* what a file of WHERE writes for IN: its name there, or for a chapter that is not listed yet, the name it would have */
const char *name_for(const Package *where, const Package *in) {
    for (size_t i = 0; i < where->needs.length; i++) if (where->needs.at[i] == in) return where->names.at[i];
    each(const Book, book, &where->books) if (*in->chapter && same(book->address, in->book)) return form("%s/%s", book->name, in->chapter);
    return in->path;
}
static const char *why_not_in(const Book *book, const char *rest) {
    Text chapters = {0};
    each(const Package, package, &built) {
        if (!same(package->book, book->address) || !*package->chapter) continue;
        const char *name = form("%s/%s", book->name, package->chapter);
        if (after_name(rest, package->chapter)) return form("%s is not listed in package.txt: `def-phrase add %s %s` adds its latest version", name, built_for, name);
        add(&chapters, "%s%s", chapters.length ? ", " : "", name);
    }
    return form("%s has no chapter %s%s%s", book->address, *rest ? rest : "of that name", chapters.length ? "; its chapters are " : "", chapters.length ? chapters.at : "");
}
const char *why_not_there(const Package *where, const char *name) {
    each(const Book, book, &where->books) {
        const char *rest = after_name(name, book->name);
        if (rest) return why_not_in(book, rest);
    }
    return NULL;
}

static bool is_in(const char *path, const char *folder) {
    size_t length = strlen(folder);
    return !strncmp(path, folder, length) && path[length] == '/';
}
const Package *package_of(const char *file) {
    const char *whole = real_path(file);
    const Package *found = NULL; /* the innermost */
    if (whole) each(const Package, package, &built) if (is_in(whole, package->folder) && (!found || strlen(package->folder) > strlen(found->folder))) found = package;
    return found ? found : app_package();
}
const Package *home_package(const Source *source) {
    if (!source->package) {
        changes(&source->package, sizeof source->package);
        ((Source *)source)->package = package_of(source->path);
    }
    return source->package;
}
static bool is_other(const Package *package) { return package && package != app_package(); }
bool in_library(const Source *source) { return is_other(home_package(source)); }
bool in_package(const char *file) { return is_other(package_of(file)); }

void list_packages(const char *folder) {
    use_packages(folder);
    const List packages = others();
    each(const Package, package, &packages)
        if (!package->shelf) printf("%s\t%s\t%s\n", package->path, *package->version ? package->version : "in its folder", package->folder);
}
