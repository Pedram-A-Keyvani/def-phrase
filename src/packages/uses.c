/* What chapters use, as the `resources` of their files say, and which folders are chapters. A chapter has no list of what it needs:
 * another chapter of its book is taken as it was tagged when this one was, and any other book by the package.txt of its own. */
#include "uses.h"
#include "books.h"
#include "kept.h"

/* ---- chapters, and the parts of one */
bool has_defs(const char *folder) {
    const List names = names_in(folder);
    each(const char, name, &names) if (is_def_file(name)) return true;
    return false;
}
/* a part of a chapter: a folder in it with a file of its name, as `machine/machine.def`, and no app of its own */
const char *part_in(const char *folder, const char *name) {
    const char *part = form("%s/%s", folder, name);
    return *name != '.' && is_there(form("%s/%s.def", part, name)) && !is_there(form("%s/package.txt", part)) ? part : NULL;
}
bool is_chapter(const char *folder) {
    if (has_defs(folder)) return true;
    const List names = names_in(folder);
    each(const char, name, &names) if (part_in(folder, name)) return true;
    return false;
}
/* what follows a name in NAME, when it is that name or something in it: `random` of `lib/random` after `lib` */
const char *after_name(const char *name, const char *prefix) {
    size_t length = strlen(prefix);
    if (strncmp(name, prefix, length)) return NULL;
    const char *rest = name + length;
    return *rest == '/' ? rest + 1 : *rest ? NULL : rest;
}

/* ---- the names that files use */
static void add_once(List *names, const char *name) {
    each(const char, before, names) if (same(before, name)) return;
    push(names, (void *)name);
}
/* of `NAME`, `NAME as OTHER` or `SHARED from NAME` */
static const char *name_in(const List *words) {
    for (size_t w = words->length - 1; w-- > 0;) if (same(words->at[w], "from")) return words->at[w + 1];
    return words->at[0];
}
static bool is_resources(const List *words) { return words->length == 1 && (same(words->at[0], "resources") || same(words->at[0], "Resources")); }
static void add_names_used(List *names, const char *file) {
    const List lines = lines_of(contents(file));
    bool under = false;
    each(const char, line, &lines) {
        const List words = words_of(line);
        if (!words.length) continue;
        if (!is_indented(line)) under = is_resources(&words);
        else if (under) add_once(names, name_in(&words));
    }
}
List names_used_by(const char *file) {
    List names = {0};
    add_names_used(&names, file);
    return names;
}
/* what the files of a chapter use, but what is in the chapter itself */
static void add_names_outside(List *names, const char *folder) {
    List found = {0};
    const List inside = names_in(folder);
    each(const char, name, &inside) {
        if (*name == '.') continue;
        const char *part = part_in(folder, name); /* any other folder there is read only when a file names it */
        if (part) add_names_outside(&found, part);
        else if (is_def_file(name)) add_names_used(&found, form("%s/%s", folder, name));
    }
    for (size_t i = 0; i < found.length; i++) { /* it grows */
        const char *name = found.at[i], *file = form("%s/%s.def", folder, name);
        if (is_there(file)) add_names_used(&found, file);
        else if (!is_folder(form("%s/%s", folder, name))) add_once(names, name);
    }
}

/* ---- what they need */
/* the chapter of the book in the folder WHERE that NAME is, or is in; NULL for none */
static const char *chapter_beside(const char *where, const char *name) {
    for (;; name = folder_of(name)) {
        if (is_there(form("%s/%s.def", where, name)) || is_folder(form("%s/%s", where, name))) return name;
        if (!strchr(name, '/')) return NULL;
    }
}
static Need *need_beside(const Need *need, const List *tags, const char *chapter) {
    const char *version = highest(tags, chapter);
    if (!version) fail(NULL, "%s %s uses %s, which had no version by then: tag it first, as %s/v0.1.0", address_of(need), need->version, chapter, chapter);
    return needed(need->book, chapter, version, chapter);
}
static void not_from_here(const Manifest *m, const Need *need, const char *name) {
    each(const Book, book, &m->books) {
        if (!is_here(book->address) || !after_name(name, book->name)) continue;
        fail(NULL, "%s uses %s, which is in the folder %s beside its app: only an app there can use that", address_of(need), name, book->address);
    }
}
List needs_in(const Need *need, const char *where) {
    const Manifest m = package_manifest(where);
    if (!*need->chapter) return m.needs;
    List names = {0}, found = {0}, tags = {0};
    add_names_outside(&names, folder_in(where, need->chapter));
    each(const char, name, &names) {
        const char *beside = chapter_beside(where, name);
        if (beside && same(beside, need->chapter)) continue;
        if (beside) {
            if (!tags.length) tags = tags_by_then(where); /* once for all */
            push(&found, need_beside(need, &tags, beside));
            continue;
        }
        not_from_here(&m, need, name);
        each(Need, listed, &m.needs) if (after_name(name, listed->name)) push(&found, listed);
    }
    return found;
}
List needs_beside(const char *folder) {
    const Manifest m = neighbour_manifest(folder);
    List names = {0}, found = {0};
    const List inside = names_in(folder);
    each(const char, name, &inside) {
        const char *chapter = form("%s/%s", folder, name);
        if (*name != '.' && is_folder(chapter)) add_names_outside(&names, chapter);
    }
    each(Need, need, &m.needs) {
        bool used = false;
        each(const char, name, &names) used |= after_name(name, need->name) != NULL;
        if (used) push(&found, need);
    }
    return found;
}
