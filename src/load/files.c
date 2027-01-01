/* Which files a name under `resources` means, and how a file is named there. */
#include <string.h>
#include "files.h"
#include "texts.h"

/* ---- a folder */
List files_in(const char *folder, Depth depth) {
    List files = {0}, names = names_in(folder);
    const char *start = start_of(folder), *part;
    each(const char, name, &names) {
        if (is_def_file(name)) {
            bool starts_here = start && same(name, start); /* that one is a program */
            if (!starts_here) push(&files, form("%s/%s", folder, name));
        } else if (depth == WITH_ITS_PARTS && (part = part_in(folder, name))) {
            const List more = files_in(part, WITH_ITS_PARTS);
            each(char, file, &more) push(&files, file);
        }
    }
    return files;
}
/* the libraries of a package's folder, by name */
static const char *libraries_in(const char *folder) {
    Text out = {0};
    const List names = names_in(folder);
    each(const char, name, &names) {
        bool file = is_def_file(name);
        if (!file && !part_in(folder, name)) continue;
        add(&out, "%s%.*s", out.length ? ", " : "", (int)(strlen(name) - (file ? strlen(".def") : 0)), name);
    }
    return out.length ? out.at : "none";
}
/* The app a file belongs to: its folder, or the nearest above it that has a package.txt. A file only read, in a package that needs
 * nothing and so has none, is of the repository it is in. */
const char *app_folder(const char *file) {
    const char *here = folder_of(file), *folder = real_path(here), *repository = NULL;
    while (folder && *folder) {
        if (is_there(form("%s/package.txt", folder))) return folder;
        if (!repository && is_there(form("%s/.git", folder))) repository = folder;
        const char *over = strrchr(folder, '/');
        folder = over ? copy(folder, over - folder) : NULL;
    }
    return reading_only && repository ? repository : here;
}

/* ---- what a name means
 * NAME.def, or every file of the folder NAME and of its parts, beside the line's file or in a folder above it, up to the top of its
 * package. Or a chapter that the line's package uses, by its name there, for every file of it (`BOOK/lists`), and NAME/FILE for one
 * of them. A package without chapters is the files at its top: those in its folders have names of their own. Anything else that has
 * a name twice is an error. A file never means itself. */
typedef struct {
    const Line *line;
    const char *name, *self; /* the line's own file */
    const char *found;       /* the file or the folder that has the name, or NULL */
    bool is_file;
    List files;
} Search;

static _Noreturn void named_twice(const Search *search, const char *other) {
    fail(search->line, "two libraries are called %s: %s and %s", search->name, search->found, other);
}
static void look_at_file(Search *search, const char *path) {
    const char *whole = real_path(path);
    if (!whole || same(whole, search->self)) return;
    if (search->found) named_twice(search, path);
    search->found = path, search->is_file = true;
    push(&search->files, (void *)path);
}
static void look_in_folder(Search *search, const char *folder, Depth depth) {
    const List files = files_in(folder, depth);
    each(const char, file, &files) {
        if (same(real_path(file), search->self)) continue;
        if (search->is_file) named_twice(search, folder);
        search->found = folder;
        push(&search->files, (void *)file);
    }
}
/* the folder of the line's file, those above it, and the top of its package: each once */
static List folders_from(const char *here, const char *top) {
    List folders = {0};
    push(&folders, (void *)here);
    const char *whole = real_path(here), *whole_top = real_path(top), *above = whole, *inside;
    while (above && whole_top && (inside = after_name(above, whole_top)) && *inside)
        push(&folders, (void *)(above = copy(above, strrchr(above, '/') - above)));
    bool there = !whole_top || (above && same(above, whole_top));
    if (!there) push(&folders, (void *)top);
    return folders;
}
static void look_near(Search *search, const char *here, const Package *owner) {
    const List folders = folders_from(here, owner->folder);
    each(const char, folder, &folders) {
        if (!real_path(folder)) continue;
        look_at_file(search, form("%s/%s.def", folder, search->name));
        look_in_folder(search, form("%s/%s", folder, search->name), WITH_ITS_PARTS);
    }
}
static void look_in_packages(Search *search, const Package *owner) {
    for (size_t i = 0; i < owner->needs.length && !search->found; i++) {
        const Package *package = owner->needs.at[i];
        const char *rest = after_name(search->name, owner->names.at[i]);
        if (!rest) continue;
        if (*rest) {
            look_at_file(search, form("%s/%s.def", package->folder, rest));
            look_in_folder(search, form("%s/%s", package->folder, rest), WITH_ITS_PARTS);
        } else look_in_folder(search, package->folder, *package->chapter ? WITH_ITS_PARTS : AT_ITS_TOP);
        if (!search->found) fail(search->line, "%s has no library %s; its libraries are %s", package->path, rest, libraries_in(package->folder));
    }
}
static _Noreturn void not_found(const Search *search, const char *here, const Package *owner) {
    const char *name = search->name, *why = why_not_there(owner, name);
    if (why) fail(search->line, "%s", why);
    const char *itself = real_path(form("%s/%s.def", here, name));
    if (itself && search->self && same(itself, search->self)) fail(search->line, "a file does not use itself: %s is this file", name);
    if (strchr(name, '/')) fail(search->line, "there is no library %s: is its package in package.txt? (`def-phrase add`)", name);
    fail(search->line, "there is no library %s", name);
}
List files_named(const Line *line, const char *name) {
    const char *here = folder_of(line->file);
    const Package *owner = package_of(line->file);
    Search search = {.line = line, .name = name, .self = real_path(line->file)};
    look_near(&search, here, owner);
    look_in_packages(&search, owner);
    if (!search.found) not_found(&search, here, owner);
    return search.files;
}

/* ---- how a file is named
 * What a file at FROM writes for the file PATH: one of its own package by its place in the package, one of another package by that
 * package's name first. */
typedef enum { BY_FOLDER, BY_FILE } By;
static const char *name_from(const char *from, const char *path, By by) {
    const Package *in = package_of(path), *where = package_of(from);
    const char *whole = real_path(path);
    if (!in || !whole) whole = last_name(path), in = NULL;
    const char *book = !in || in == where ? NULL : where ? name_for(where, in) : in->path;
    if (book && *in->chapter) return book; /* a chapter's name brings all its files */
    const char *inside = in ? whole + strlen(in->folder) + 1 : whole;
    const char *slash = by == BY_FOLDER ? strchr(inside, '/') : NULL;
    const char *name = copy(inside, slash ? (size_t)(slash - inside) : strlen(inside) - strlen(".def"));
    return book ? form("%s/%s", book, name) : name;
}
const char *use_name(const char *from, const char *path) { return name_from(from, path, BY_FOLDER); }
const char *use_file(const char *from, const char *path) { return name_from(from, path, BY_FILE); }
