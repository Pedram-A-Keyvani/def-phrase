/* package.txt: what a package takes from others, and package.sum: what the app is built with, each at its version.
 *
 *     start my-app.def                              the file the app begins in
 *     lib from github.com/someone/words             a book, by the name the app gives it
 *         lists   v0.2.0                            a chapter of it: the resource `lib/lists`
 *         random  v0.1.3
 *     shapes from github.com/someone/shapes v1.2.0  a package without chapters: the resource `shapes`
 *     bmi from ../bmi                               another app of this repository: its chapters, as they are
 *     replace github.com/someone/words => ../words  a folder in place of a book, to work on it
 *     packages in .packages                         where the app keeps its packages, in place of the folder for all apps
 *     needs def-phrase v0.59.0                      in a book: the compiler it is written for, or a newer one
 */
#include <stdio.h>
#include "manifest.h"
#include "kept.h"

/* ---- a line of package.txt. Each `read_...` is false for a line that is not its kind, which then is another's, or wrong */
typedef struct {
    Manifest *m;
    const char *said_at;     /* `package.txt, line 3: ` */
    const char **word;
    size_t words;
    const Book *book;        /* the one whose chapters the indented lines are */
} Reading;
static bool has_word(const Reading *r, size_t n, const char *word) { return n < r->words && same(r->word[n], word); }

/* `    lists v0.2.0` */
static void read_chapter(Reading *r) {
    bool fits = r->book && r->words == 2 && is_address(r->word[0]) && is_version(r->word[1]);
    if (!fits) fail(NULL, "%sunder a `NAME from ADDRESS` line, a line is a chapter of it and its version, like `lists v0.1.0`", r->said_at);
    const char *name = form("%s/%s", r->book->name, r->word[0]);
    each(const Need, before, &r->m->needs) if (same(before->name, name)) fail(NULL, "%s%s is listed already", r->said_at, r->word[0]);
    push(&r->m->needs, needed(r->book->address, r->word[0], r->word[1], name));
}
static bool read_start(Reading *r) {
    if (!has_word(r, 0, "start") || r->words != 2 || r->m->start || !is_package_file(r->word[1])) return false;
    r->m->start = r->word[1];
    return true;
}
/* beside package.txt, or beside the apps that share it, with a dot first so that it is no chapter */
static bool is_packages_folder(const char *folder) {
    while (!strncmp(folder, "../", strlen("../"))) folder += strlen("../");
    return *folder == '.' && folder[1] && folder[1] != '.' && !strpbrk(folder, "/\\:");
}
static bool read_packages(Reading *r) {
    if (!has_word(r, 0, "packages") || !has_word(r, 1, "in") || r->words != 3) return false;
    if (r->m->packages) fail(NULL, "%s`packages in` is said already", r->said_at);
    if (!is_packages_folder(r->word[2]))
        fail(NULL, "%s%s is no folder for packages: write one beside package.txt whose name starts with a dot, so that it is no chapter of the app (`packages in .packages`), or one that apps beside each other share (`packages in ../.packages`)", r->said_at, r->word[2]);
    r->m->packages = r->word[2];
    return true;
}
static bool read_book(Reading *r) {
    bool whole = r->words == 4; /* with a version: it has no chapters */
    if (!has_word(r, 1, "from") || (r->words != 3 && !whole) || !is_package_name(r->word[0])) return false;
    const char *name = r->word[0], *address = r->word[2];
    if (is_here(address) ? whole : !is_address(address) || (whole && !is_version(r->word[3]))) return false;
    each(const Book, before, &r->m->books) {
        if (same(before->name, name)) fail(NULL, "%s%s is the name of %s already", r->said_at, name, before->address);
        if (same(before->address, address)) fail(NULL, "%s%s is listed already", r->said_at, address);
    }
    Book *book = take(sizeof *book);
    *book = (Book){name, address};
    push(&r->m->books, book);
    if (whole) push(&r->m->needs, needed(address, "", r->word[3], name));
    else if (!is_here(address)) r->book = book;
    return true;
}
static bool read_replace(Reading *r) {
    if (!has_word(r, 0, "replace") || !has_word(r, 2, "=>") || r->words != 4 || !is_address(r->word[1])) return false;
    Replace *replace = take(sizeof *replace);
    *replace = (Replace){r->word[1], slashed(r->word[3])};
    push(&r->m->replaces, replace);
    return true;
}
static bool read_compiler(Reading *r) {
    if (!has_word(r, 0, "needs") || !has_word(r, 1, "def-phrase") || r->words != 3 || !is_version(r->word[2])) return false;
    const char *mine = DEF_PHRASE_VERSION, *wanted = r->word[2];
    bool too_old = is_version(mine) && is_newer(wanted, mine); /* one built from the source between two versions is not asked */
    if (too_old) fail(NULL, "%sthis needs def-phrase %s, and yours is %s: install the newest, https://github.com/Pedram-A-Keyvani/def-phrase#install", r->said_at, wanted, mine);
    return true;
}
static void read_line(Reading *r, const char *line) {
    if (is_indented(line)) { read_chapter(r); return; }
    r->book = NULL;
    if (read_start(r) || read_packages(r) || read_book(r) || read_replace(r) || read_compiler(r)) return;
    fail(NULL, "%sa line is `start FILE`, `NAME from ADDRESS` with a line for each chapter under it (`    lists v0.1.0`), "
               "`NAME from ADDRESS v1.0.0` for a package without chapters, `NAME from ../FOLDER`, `replace ADDRESS => FOLDER`, `packages in .packages`, or `needs def-phrase v1.0.0`", r->said_at);
}

/* ---- package.txt */
Manifest manifest_from(const char *file, const char *text) {
    Manifest m = {.file = file};
    Reading r = {.m = &m};
    const List lines = lines_of(text);
    for (size_t i = 0; i < lines.length; i++) {
        const List words = words_of(lines.at[i]);
        r.word = (const char **)words.at, r.words = words.length;
        if (!r.words || !strncmp(r.word[0], "//", strlen("//"))) continue;
        r.said_at = form("%s, line %zu: ", file, i + 1);
        read_line(&r, lines.at[i]);
    }
    return m;
}
static Manifest manifest_in(const char *folder, Manifest_there there) {
    const char *file = form("%s/package.txt", folder);
    if (is_there(file)) return manifest_from(file, contents(file));
    if (there == HAS_ONE) fail(NULL, "there is no %s: `def-phrase new` makes one", file);
    return (Manifest){.file = file};
}
Manifest package_manifest(const char *folder) { return manifest_in(folder, MAY_HAVE_NONE); }
Manifest neighbour_manifest(const char *folder) { return manifest_in(folder, HAS_ONE); }
Manifest app_manifest(const char *folder, Manifest_there there) {
    const Manifest m = manifest_in(folder, there);
    if (m.packages) keep_packages_in(form("%s/%s", real_path(folder), m.packages)); /* the line is nothing in a package that another uses */
    return m;
}
const char *start_of(const char *folder) {
    return is_there(form("%s/package.txt", folder)) ? package_manifest(folder).start : NULL;
}

/* ---- folders in place of repositories */
const Replace *replacement(const Manifest *app, const char *book) {
    each(const Replace, replace, &app->replaces) if (same(replace->book, book)) return replace;
    return NULL;
}
/* from where package.txt is, unless it is a whole path */
const char *folder_instead(const char *app, const Replace *replace) {
    return from_the_top(replace->folder) ? replace->folder : form("%s/%s", app, replace->folder);
}
const char *folder_here(const char *app, const Manifest *m, const Book *book) {
    const char *folder = form("%s/%s", app, book->address);
    if (!real_path(folder)) fail(NULL, "%s: `%s from %s`: there is no folder %s", m->file, book->name, book->address, folder);
    return folder;
}

/* ---- package.sum: a line is ADDRESS TAG HASH */
static const char *sum_file(const char *folder) { return form("%s/package.sum", folder); }
static Need *sum_line(const List *words) { /* NULL when it is none */
    if (words->length != 3) return NULL;
    const char *address = words->at[0], *tag = words->at[1], *version = last_name(tag);
    if (!is_address(address) || !is_version(version)) return NULL;
    Need *need = needed(address, version > tag ? folder_of(tag) : "", version, NULL);
    need->hash = words->at[2];
    return need;
}
List sum_of(const char *folder) {
    const char *file = sum_file(folder);
    const List lines = lines_of(contents(file));
    List sum = {0};
    for (size_t i = 0; i < lines.length; i++) {
        const List words = words_of(lines.at[i]);
        if (!words.length) continue;
        Need *need = sum_line(&words);
        if (!need) fail(NULL, "%s, line %zu: a line is ADDRESS TAG HASH, as `def-phrase install` writes it", file, i + 1);
        push(&sum, need);
    }
    return sum;
}
static void sort_by_address(List *needs) {
    for (size_t i = 1; i < needs->length; i++) {
        Need *one = needs->at[i];
        size_t to = i;
        for (; to && strcmp(address_of(needs->at[to - 1]), address_of(one)) > 0; to--) needs->at[to] = needs->at[to - 1];
        needs->at[to] = one;
    }
}
void write_sum(const char *folder, List sum) {
    const char *file = sum_file(folder);
    if (!sum.length) { remove(file); return; }
    sort_by_address(&sum);
    Text out = {0};
    each(const Need, need, &sum) add(&out, "%s %s %s\n", need->book, tag_of(need), need->hash);
    write_file(file, out.at);
}
