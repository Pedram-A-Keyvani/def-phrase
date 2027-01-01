/* Packages. What a program uses comes from a git repository, called a book here: a folder of chapters, each a folder
 * of its own with versions of its own, or one package as a whole. An app says in its package.txt where its books are
 * found, and the version of each chapter it takes:
 *     start my-app.def                              the file the app begins in
 *     lib from github.com/someone/words             a book, by the name the app gives it
 *         lists   v0.2.0                            a chapter of it: the resource `lib/lists`
 *         random  v0.1.3
 *     shapes from github.com/someone/shapes v1.2.0  a package without chapters: the resource `shapes`
 *     bmi from ../bmi                               another app of this repository: its chapters, as they are
 *     replace github.com/someone/words => ../words  a folder in place of a book, to work on it
 *     packages in .packages                         where the app keeps its packages, in place of the folder for all apps
 *     needs def-phrase v0.59.0                     in a book: the compiler it is written for, or a newer one
 * The one package.txt is for the whole folder: its own chapters have none, and are not listed.
 * A version is a tag: `random/v0.1.3` for a chapter, `v1.2.0` for a whole package. What a chapter uses, its files say
 * under `resources`: another chapter of its book is taken as it was tagged when this one was, and any other book by
 * the package.txt of its own. Of the versions asked for, the highest is used. package.sum lists the version of each
 * chapter and package the app is built with, and a hash of what it holds. Each is kept once for the machine, in
 * ~/.def-phrase/pkg/ADDRESS/CHAPTER@VERSION, unless the app says `packages in`. Only `new`, `add`, `remove` and `install` fetch anything; compiling
 * never does. */
#include "inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* the book a new app starts with, and the chapter of it that has its first program, in the file `story.txt` */
#define STARTER_NAME "lib"
#define STARTER "github.com/Pedram-A-Keyvani/def-phrase-lib"

typedef struct { const char *book, *chapter, *version, *hash, *name; } Need; /* chapter: "" for a whole package; name: what the package that needs it calls it */
typedef struct { const char *book, *folder; } Replace;
typedef struct { const char *file, *start, *packages; List books, needs, replaces; /* of Book, Need, Replace */ } Manifest;

static const char *own_cache; /* where the app's `packages in FOLDER` line says; NULL without one */
const char *package_cache(void) {
    if (own_cache) return own_cache;
    const char *set = slashed(getenv("DEF_PHRASE_PKG")), *home = home_folder();
    if (set) return set;
    if (!home) fail(NULL, "there is no HOME folder: set DEF_PHRASE_PKG");
    return form("%s/.def-phrase/pkg", home);
}

/* ---- addresses and versions */
static bool address_ok(const char *path) {
    if (!*path || path[0] == '-' || path[0] == '/' || strstr(path, "..") || strstr(path, "//") || path[strlen(path) - 1] == '/') return false;
    for (const char *c = path; *c; c++)
        if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./", *c)) return false;
    return true;
}
/* a file of the package: a .def name inside its folder */
static bool file_ok(const char *name) {
    size_t length = strlen(name);
    return length > 4 && !strcmp(name + length - 4, ".def") && address_ok(name);
}
static bool numbers(const char *version, long *three) {
    char *end;
    if (version[0] != 'v') return false;
    const char *at = version + 1;
    for (int i = 0; i < 3; i++) {
        if (*at < '0' || *at > '9') return false;
        three[i] = strtol(at, &end, 10);
        at = end;
        if (i < 2 && *at++ != '.') return false;
    }
    return !*at;
}
static int newer(const char *a, const char *b) {
    long x[3], y[3];
    numbers(a, x), numbers(b, y);
    for (int i = 0; i < 3; i++)
        if (x[i] != y[i]) return x[i] > y[i] ? 1 : -1;
    return 0;
}
static bool version_ok(const char *version) { long three[3]; return numbers(version, three); }
/* the last word of the address: what a program calls it (`.../shapes/v2` is `shapes`) */
static const char *short_name(const char *path) {
    size_t length = strlen(path);
    const char *slash = strrchr(path, '/');
    if (slash && slash[1] == 'v' && slash[2] && strspn(slash + 2, "0123456789") == strlen(slash + 2)) {
        length = (size_t)(slash - path);
        slash = NULL;
        for (const char *c = path; c < path + length; c++)
            if (*c == '/') slash = c;
    }
    const char *from = slash ? slash + 1 : path;
    return copy(from, path + length - from);
}

/* ---- git; only the usual ways of fetching are allowed */
/* git with these arguments, ended by NULL: whether all went well, and what it said in *SAID. What goes wrong it says itself. */
static bool git(const char *const *arguments, const char **said) {
    List all = {0};
    push(&all, "git");
    for (; *arguments; arguments++) push(&all, (void *)*arguments);
    environment("GIT_ALLOW_PROTOCOL", "https:ssh:git:file");
    environment("GIT_TERMINAL_PROMPT", "0");
    int status;
    const char *text = said_by(&all, false, &status);
    if (said) *said = text;
    return !status;
}
static const char *url_of(const char *book) { return form("https://%s.git", book); }
/* what a need is called in a message, and its tag */
static const char *address_of(const Need *need) { return *need->chapter ? form("%s/%s", need->book, need->chapter) : need->book; }
static const char *tag_of(const Need *need) { return *need->chapter ? form("%s/%s", need->chapter, need->version) : need->version; }
static bool same_need(const Need *a, const Need *b) { return !strcmp(a->book, b->book) && !strcmp(a->chapter, b->chapter); }
/* where the book is kept as it was at the need's version, and the folder of the need in it */
static const char *kept(const Need *need) { return form("%s/%s@%s", package_cache(), address_of(need), need->version); }
static const char *folder_in(const char *book, const char *chapter) { return *chapter ? form("%s/%s", book, chapter) : book; }

/* A copy of the book's repository, with all its tags, fetched once a run when something new is asked of it: every
 * chapter is taken from there. */
static List fetched; /* of char: the books fetched in this run */
static const char *copy_of(const char *book) { return form("%s/%s.git", package_cache(), book); }
static bool fetched_now(const char *book) {
    for (size_t i = 0; i < fetched.length; i++)
        if (!strcmp(fetched.at[i], book)) return true;
    return false;
}
static bool copied(const char *book, bool must) {
    const char *copy_here = copy_of(book);
    if (fetched_now(book)) return true;
    if (is_folder(copy_here)) {
        const char *again[] = {"-C", copy_here, "fetch", "-q", "--prune", "origin", NULL};
        if (!git(again, NULL)) fail(NULL, "git could not reach %s", url_of(book));
    } else {
        make_folders(package_cache());
        const char *fresh = new_folder(form("%s/.new-", package_cache()));
        if (!fresh) fail(NULL, "cannot make a folder in %s", package_cache());
        const char *all[] = {"clone", "-q", "--mirror", "--", url_of(book), fresh, NULL};
        List quietly = {0};
        push(&quietly, "git");
        for (const char *const *one = all; *one; one++) push(&quietly, (void *)*one);
        environment("GIT_ALLOW_PROTOCOL", "https:ssh:git:file"), environment("GIT_TERMINAL_PROMPT", "0");
        int status;
        said_by(&quietly, !must, &status);
        if (status) {
            remove_folder(fresh);
            if (must) fail(NULL, "git could not reach %s", url_of(book));
            return false;
        }
        make_folders(copy(copy_here, strrchr(copy_here, '/') - copy_here));
        if (rename(fresh, copy_here)) remove_folder(fresh), fail(NULL, "cannot keep %s in %s", book, package_cache());
    }
    push(&fetched, (void *)book);
    return true;
}
/* the tags of a repository that are versions, of what is in HEAD alone when MERGED */
static List tags_in(const char *repository, bool merged) {
    const char *said;
    const char *ask[] = {"-C", repository, "tag", "--list", merged ? "--merged" : NULL, "HEAD", NULL};
    if (!git(ask, &said)) fail(NULL, "cannot read the tags of %s", repository);
    List tags = {0};
    for (char *line = strtok((char *)said, "\r\n"); line; line = strtok(NULL, "\r\n")) push(&tags, line);
    return tags;
}
/* the highest version of a chapter ("" for the whole) among tags, or NULL */
static const char *highest(const List *tags, const char *chapter) {
    const char *best = NULL;
    size_t length = strlen(chapter);
    for (size_t i = 0; i < tags->length; i++) {
        const char *tag = tags->at[i], *version = tag;
        if (length && (strncmp(tag, chapter, length) || tag[length] != '/')) continue;
        if (length) version = tag + length + 1;
        if (version_ok(version) && (!best || newer(version, best) > 0)) best = version;
    }
    return best;
}
/* the chapters that have a version among tags, as a list to read: `lists, random` */
static const char *chapters_among(const List *tags) {
    List names = {0};
    Text out = {0};
    for (size_t i = 0; i < tags->length; i++) {
        const char *tag = tags->at[i], *slash = strrchr(tag, '/');
        if (!slash || !version_ok(slash + 1)) continue;
        const char *name = copy(tag, slash - tag);
        bool said = false;
        for (size_t n = 0; n < names.length; n++) said |= !strcmp(names.at[n], name);
        if (said) continue;
        push(&names, (void *)name);
        add(&out, "%s%s", out.length ? ", " : "", name);
    }
    return out.length ? out.at : NULL;
}
static const char *latest(const char *book, const char *chapter) {
    copied(book, true);
    List tags = tags_in(copy_of(book), false);
    const char *best = highest(&tags, chapter), *chapters = chapters_among(&tags);
    if (!*chapter && chapters) fail(NULL, "%s has chapters, each with versions of its own: say which one, as %s/CHAPTER. They are %s", book, book, chapters);
    if (!best && *chapter) fail(NULL, "%s has no chapter %s with a version%s%s", book, chapter, chapters ? "; its chapters are " : ": a version is a tag like CHAPTER/v1.0.0", chapters ? chapters : "");
    if (!best) fail(NULL, "%s has no version: a version is a tag like v1.0.0", book);
    return best;
}
/* a hash of what a kept chapter holds, or a kept package */
static const char *tree_of(const char *folder, const char *chapter) {
    const char *said;
    const char *ask[] = {"-C", folder, "rev-parse", form("HEAD^{commit}:%s", chapter), NULL};
    if (!git(ask, &said)) fail(NULL, "cannot read %s", folder);
    return copy(said, strcspn(said, "\r\n"));
}
static List recorded; /* of Need: package.sum as it was, to tell a tag that was moved */
static bool tag_moved(const Need *need, const char *folder) {
    for (size_t i = 0; i < recorded.length; i++) {
        const Need *before = recorded.at[i];
        if (same_need(before, need) && !strcmp(before->version, need->version) && strcmp(before->hash, tree_of(folder, need->chapter))) return true;
    }
    return false;
}
/* the book as it was at the need's version, fetched if it is not there yet */
static const char *fetch(const Need *need) {
    const char *folder = kept(need), *tag = tag_of(need), *was_moved = form("%s %s is not what package.sum recorded: its tag was moved", address_of(need), need->version);
    if (is_folder(folder)) {
        if (tag_moved(need, folder)) fail(NULL, "%s", was_moved);
        return folder;
    }
    copied(need->book, true);
    printf("fetching %s %s\n", address_of(need), need->version);
    const char *clone = new_folder(form("%s/.new-", package_cache()));
    if (!clone) fail(NULL, "cannot make a folder in %s", package_cache());
    const char *cloning[] = {"clone", "-q", "--no-checkout", "--", copy_of(need->book), clone, NULL};
    if (!git(cloning, NULL)) remove_folder(clone), fail(NULL, "git could not take %s", need->book);
    const char *known[] = {"-C", clone, "rev-parse", "-q", "--verify", form("refs/tags/%s^{commit}", tag), NULL};
    if (!git(known, NULL)) remove_folder(clone), fail(NULL, "%s has no tag %s: push it (`git push origin %s`), or ask for another version", need->book, tag, tag);
    const char *checkout[] = {"-C", clone, "-c", "advice.detachedHead=false", "checkout", "-q", "--detach", form("refs/tags/%s", tag), NULL};
    if (!git(checkout, NULL)) remove_folder(clone), fail(NULL, "%s has no version %s", address_of(need), need->version);
    if (!is_folder(folder_in(clone, need->chapter))) remove_folder(clone), fail(NULL, "%s has no folder %s at its tag %s", need->book, need->chapter, tag);
    if (tag_moved(need, clone)) remove_folder(clone), fail(NULL, "%s", was_moved); /* before it is kept */
    make_folders(copy(folder, strrchr(folder, '/') - folder));
    if (rename(clone, folder)) remove_folder(clone), fail(NULL, "cannot keep %s in %s", address_of(need), package_cache());
    return folder;
}

/* ---- package.txt and package.sum */
static bool name_ok(const char *name) {
    if (!*name || !strcmp(name, "kernel")) return false;
    for (const char *c = name; *c; c++)
        if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_", *c)) return false;
    return true;
}
static List lines_of(const char *text) {
    List lines = {0};
    for (char *line; (line = next_line(&text));) push(&lines, copy(line, strcspn(line, "\r\n")));
    return lines;
}
/* a book that is a folder here, `../bmi`: it has no versions, its chapters are as they are */
static bool is_here(const char *address) { return !strncmp(address, "./", 2) || !strncmp(address, "../", 3); }
static List words_of(const char *line) {
    List words = {0};
    char *rest;
    for (char *one = strtok_r(copy(line, strlen(line)), " \t", &rest); one; one = strtok_r(NULL, " \t", &rest)) push(&words, one);
    return words;
}
static Need *needed(const char *book, const char *chapter, const char *version, const char *hash, const char *name) {
    Need *need = take(sizeof *need);
    *need = (Need){book, chapter, version, hash, name};
    return need;
}
static Manifest manifest_from(const char *file, const char *text) {
    Manifest m = {file, NULL, NULL, {0}, {0}, {0}};
    const Book *book = NULL; /* the one whose chapters the indented lines are */
    List lines = lines_of(text);
    for (size_t i = 0; i < lines.length; i++) {
        const char *line = lines.at[i], *say = form("%s, line %zu: ", file, i + 1);
        List all = words_of(line);
        const char **word = (const char **)all.at;
        size_t words = all.length;
        if (!words || !strncmp(word[0], "//", 2)) continue;
        if (*line == ' ' || *line == '\t') {
            if (!book || words != 2 || !address_ok(word[0]) || !version_ok(word[1])) fail(NULL, "%sunder a `NAME from ADDRESS` line, a line is a chapter of it and its version, like `lists v0.1.0`", say);
            for (size_t n = 0; n < m.needs.length; n++)
                if (!strcmp(((Need *)m.needs.at[n])->name, form("%s/%s", book->name, word[0]))) fail(NULL, "%s%s is listed already", say, word[0]);
            push(&m.needs, needed(book->address, word[0], word[1], NULL, form("%s/%s", book->name, word[0])));
            continue;
        }
        book = NULL;
        if (!strcmp(word[0], "start") && words == 2 && !m.start && file_ok(word[1])) m.start = word[1];
        else if (!strcmp(word[0], "packages") && words == 3 && !strcmp(word[1], "in")) {
            if (m.packages) fail(NULL, "%s`packages in` is said already", say);
            const char *name = word[2];
            while (!strncmp(name, "../", 3)) name += 3;
            if (*name != '.' || !name[1] || name[1] == '.' || strpbrk(name, "/\\:"))
                fail(NULL, "%s%s is no folder for packages: write one beside package.txt whose name starts with a dot, so that it is no chapter of the app (`packages in .packages`), or one that apps beside each other share (`packages in ../.packages`)", say, word[2]);
            m.packages = word[2];
        } else if (words >= 3 && words <= 4 && !strcmp(word[1], "from") && name_ok(word[0]) && (is_here(word[2]) ? words == 3 : address_ok(word[2]) && (words == 3 || version_ok(word[3])))) {
            for (size_t n = 0; n < m.books.length; n++) {
                const Book *before = m.books.at[n];
                if (!strcmp(before->name, word[0])) fail(NULL, "%s%s is the name of %s already", say, word[0], before->address);
                if (!strcmp(before->address, word[2])) fail(NULL, "%s%s is listed already", say, word[2]);
            }
            Book *made = take(sizeof *made);
            *made = (Book){word[0], word[2]};
            push(&m.books, made);
            if (words == 4) push(&m.needs, needed(word[2], "", word[3], NULL, word[0]));
            else if (!is_here(word[2])) book = made;
        } else if (!strcmp(word[0], "replace") && words == 4 && !strcmp(word[2], "=>") && address_ok(word[1])) {
            Replace *replace = take(sizeof *replace);
            *replace = (Replace){word[1], slashed(word[3])};
            push(&m.replaces, replace);
        } else if (!strcmp(word[0], "needs") && words == 3 && !strcmp(word[1], "def-phrase") && version_ok(word[2])) {
            const char *mine = DEF_PHRASE_VERSION; /* one built from the source between two versions is not asked */
            if (version_ok(mine) && newer(word[2], mine) > 0) fail(NULL, "%sthis needs def-phrase %s, and yours is %s: install the newest, https://github.com/Pedram-A-Keyvani/def-phrase#install", say, word[2], mine);
        } else fail(NULL, "%sa line is `start FILE`, `NAME from ADDRESS` with a line for each chapter under it (`    lists v0.1.0`), "
                          "`NAME from ADDRESS v1.0.0` for a package without chapters, `NAME from ../FOLDER`, `replace ADDRESS => FOLDER`, `packages in .packages`, or `needs def-phrase v1.0.0`", say);
    }
    return m;
}
/* a package that needs nothing has no package.txt, unless it is the app (`required`) */
static Manifest manifest_of(const char *folder, bool required) {
    const char *file = form("%s/package.txt", folder);
    if (!is_there(file) && required) fail(NULL, "there is no %s: `def-phrase new` makes one", file);
    return is_there(file) ? manifest_from(file, contents(file)) : (Manifest){file, NULL, NULL, {0}, {0}, {0}};
}
/* that of the app: its packages are where it says. The line is nothing in a package that another one uses */
static Manifest app_manifest(const char *folder, bool required) {
    Manifest m = manifest_of(folder, required);
    if (m.packages) own_cache = form("%s/%s", real_path(folder), m.packages);
    return m;
}
static Manifest manifest(const char *folder) { return app_manifest(folder, true); }
static const Replace *replacement(const Manifest *app, const char *book) {
    for (size_t i = 0; i < app->replaces.length; i++)
        if (!strcmp(((Replace *)app->replaces.at[i])->book, book)) return app->replaces.at[i];
    return NULL;
}
/* a folder after `=>` is from where package.txt is, or where it says when it is a whole path */
static const char *replaced(const char *folder, const Replace *replace) {
    return from_the_top(replace->folder) ? replace->folder : form("%s/%s", folder, replace->folder);
}
/* a line of package.sum is ADDRESS TAG HASH */
static List sum_of(const char *folder) {
    List found = {0};
    const char *path = form("%s/package.sum", folder);
    List lines = lines_of(contents(path));
    for (size_t i = 0; i < lines.length; i++) {
        List words = words_of(lines.at[i]);
        if (!words.length) continue;
        const char *tag = words.length == 3 ? words.at[1] : "", *slash = strrchr(tag, '/'), *version = slash ? slash + 1 : tag;
        if (words.length != 3 || !address_ok(words.at[0]) || !version_ok(version))
            fail(NULL, "%s, line %zu: a line is ADDRESS TAG HASH, as `def-phrase install` writes it", path, i + 1);
        push(&found, needed(words.at[0], slash ? copy(tag, slash - tag) : "", version, words.at[2], NULL));
    }
    return found;
}
static void write_file(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    if (!file || fputs(text, file) < 0 || fclose(file)) fail(NULL, "cannot write %s", path);
}
static void write_sum(const char *folder, List sum) {
    const char *path = form("%s/package.sum", folder);
    for (size_t i = 1; i < sum.length; i++) /* by address, then chapter */
        for (size_t j = i; j && strcmp(address_of(sum.at[j - 1]), address_of(sum.at[j])) > 0; j--) {
            void *swap = sum.at[j];
            sum.at[j] = sum.at[j - 1], sum.at[j - 1] = swap;
        }
    if (!sum.length) { remove(path); return; }
    Text out = {0};
    for (size_t i = 0; i < sum.length; i++) add(&out, "%s %s %s\n", ((Need *)sum.at[i])->book, tag_of(sum.at[i]), ((Need *)sum.at[i])->hash);
    write_file(path, out.at);
}
/* The text of a package.txt with NEED in it at its version: in its line when it is listed, else after the others of
 * its book, or with a line for the book when that is new. The versions of a book's chapters are kept in a column. */
static const char *with_need(const Manifest *m, const char *text, const Need *need, const char *book_name) {
    List lines = lines_of(text), out = {0};
    size_t wide = strlen(need->chapter);
    for (size_t i = 0; i < m->needs.length; i++) {
        const Need *other = m->needs.at[i];
        if (!strcmp(other->book, need->book) && strlen(other->chapter) > wide) wide = strlen(other->chapter);
    }
    const char *mine = *need->chapter ? form("    %-*s  %s", (int)wide, need->chapter, need->version) : form("%s from %s %s", book_name, need->book, need->version);
    bool inside = false, written = false;
    size_t after = 0; /* where a new chapter's line goes */
    for (size_t i = 0; i < lines.length; i++) {
        const char *line = lines.at[i];
        List words = words_of(line);
        bool under = *line == ' ' || *line == '\t';
        if (words.length && !under) inside = words.length >= 3 && !strcmp(words.at[1], "from") && !strcmp(words.at[2], need->book);
        if (inside && words.length && !under) {
            if (!*need->chapter) line = mine, written = true;
            else if (words.length == 4) line = form("%s from %s", (char *)words.at[0], need->book);
        } else if (inside && words.length == 2) {
            bool same = !strcmp(words.at[0], need->chapter);
            line = same ? mine : form("    %-*s  %s", (int)wide, (char *)words.at[0], (char *)words.at[1]);
            written |= same;
        }
        push(&out, (void *)line);
        if (inside && words.length) after = out.length;
    }
    if (!written && !after) {
        if (out.length && *need->chapter && m->books.length) push(&out, "");
        if (*need->chapter) push(&out, (void *)form("%s from %s", book_name, need->book));
        after = out.length;
    }
    Text whole = {0};
    for (size_t i = 0; i <= out.length; i++) {
        if (i == after && !written) add(&whole, "%s\n", mine);
        if (i < out.length) add(&whole, "%s\n", (char *)out.at[i]);
    }
    return whole.at;
}
/* the same without it, and without its book when nothing else is taken from there */
static const char *without_need(const Manifest *m, const char *text, const Need *need) {
    size_t others = 0;
    for (size_t i = 0; i < m->needs.length; i++) others += !strcmp(((Need *)m->needs.at[i])->book, need->book) && !same_need(m->needs.at[i], need);
    List lines = lines_of(text);
    Text out = {0};
    add(&out, "%s", "");
    bool inside = false;
    for (size_t i = 0; i < lines.length; i++) {
        const char *line = lines.at[i];
        List words = words_of(line);
        bool under = *line == ' ' || *line == '\t';
        if (words.length && !under) inside = words.length >= 3 && !strcmp(words.at[1], "from") && !strcmp(words.at[2], need->book);
        if (inside && words.length && (under ? !strcmp(words.at[0], need->chapter) : !others)) continue;
        add(&out, "%s\n", line);
    }
    return out.at;
}

/* ---- what the files of a chapter use, as their `resources` say */
static void names_used(const char *file, List *names) {
    List lines = lines_of(contents(file));
    bool under = false;
    for (size_t i = 0; i < lines.length; i++) {
        const char *line = lines.at[i];
        List words = words_of(line);
        if (!words.length) continue;
        if (*line != ' ' && *line != '\t') { under = words.length == 1 && (!strcmp(words.at[0], "resources") || !strcmp(words.at[0], "Resources")); continue; }
        if (!under) continue;
        const char *name = words.at[0]; /* `NAME`, `NAME as OTHER`, or `SHARED from NAME` */
        for (size_t w = 0; w + 1 < words.length; w++)
            if (!strcmp(words.at[w], "from")) name = words.at[w + 1];
        bool known = false;
        for (size_t n = 0; n < names->length; n++) known |= !strcmp(names->at[n], name);
        if (!known) push(names, (void *)name);
    }
}
static bool is_def(const char *name) {
    size_t length = strlen(name);
    return length > 4 && !strcmp(name + length - 4, ".def");
}
static void all_names_used(const char *folder, List *names) {
    List inside = names_in(folder), found = {0};
    for (size_t i = 0; i < inside.length; i++) {
        const char *name = inside.at[i], *path = form("%s/%s", folder, name);
        if (*name == '.') continue;
        if (part_in(folder, name)) all_names_used(path, &found); /* any other folder there is read only when a file names it */
        else if (is_def(name)) names_used(path, &found);
    }
    for (size_t i = 0; i < found.length; i++) { /* but what is in the folder itself */
        const char *name = found.at[i];
        const char *file = form("%s/%s.def", folder, name);
        bool known = is_there(file) || is_folder(form("%s/%s", folder, name));
        if (is_there(file)) names_used(file, &found);
        for (size_t n = 0; !known && n < names->length; n++) known = !strcmp(names->at[n], name);
        if (!known) push(names, (void *)name);
    }
}
static bool has_defs(const char *folder) {
    List names = names_in(folder);
    for (size_t i = 0; i < names.length; i++)
        if (is_def(names.at[i])) return true;
    return false;
}
/* a part of a chapter: a folder in it with a file of its name, as `machine/machine.def`, and no app of its own */
const char *part_in(const char *folder, const char *name) {
    const char *part = form("%s/%s", folder, name);
    return *name != '.' && is_there(form("%s/%s.def", part, name)) && !is_there(form("%s/package.txt", part)) ? part : NULL;
}
/* a chapter: a folder with .def files, or with parts */
bool is_chapter(const char *folder) {
    if (has_defs(folder)) return true;
    List names = names_in(folder);
    for (size_t i = 0; i < names.length; i++)
        if (part_in(folder, names.at[i])) return true;
    return false;
}
/* what follows a name in NAME, when it is that name or something in it: `random` of `lib/random` after `lib` */
const char *after_name(const char *name, const char *prefix) {
    size_t length = strlen(prefix);
    if (strncmp(name, prefix, length) || (name[length] && name[length] != '/')) return NULL;
    return name[length] ? name + length + 1 : name + length;
}
/* What a chapter needs, with its book at WHERE: the chapters beside it that its files name, each as it was tagged by
 * then, and what they name of other books, as the book's own package.txt lists it. */
static List needs_in(const Need *need, const char *where) {
    Manifest m = manifest_of(where, false);
    if (!*need->chapter) return m.needs;
    List found = {0}, names = {0}, tags = {0};
    const char *folder = folder_in(where, need->chapter);
    all_names_used(folder, &names);
    for (size_t i = 0; i < names.length; i++) {
        const char *name = names.at[i], *beside = NULL;
        for (const char *part = name; part && !beside; part = strrchr(part, '/') ? copy(part, strrchr(part, '/') - part) : NULL)
            if (is_there(form("%s/%s.def", where, part)) || is_folder(form("%s/%s", where, part))) beside = part;
        if (beside) {
            if (!strcmp(beside, need->chapter)) continue;
            if (!tags.length) tags = tags_in(where, true);
            const char *version = highest(&tags, beside);
            if (!version) fail(NULL, "%s %s uses %s, which had no version by then: tag it first, as %s/v0.1.0", address_of(need), need->version, beside, beside);
            push(&found, needed(need->book, beside, version, NULL, beside));
        }
        for (size_t n = 0; n < m.books.length && !beside; n++) {
            const Book *book = m.books.at[n];
            if (is_here(book->address) && after_name(name, book->name))
                fail(NULL, "%s uses %s, which is in the folder %s beside its app: only an app there can use that", address_of(need), name, book->address);
        }
        for (size_t n = 0; n < m.needs.length && !beside; n++)
            if (after_name(name, ((Need *)m.needs.at[n])->name)) push(&found, m.needs.at[n]);
    }
    return found;
}

/* what the chapters of an app beside this one, in FOLDER, use of other books */
static List needs_beside(const char *folder) {
    Manifest m = manifest_of(folder, true);
    List found = {0}, names = {0}, inside = names_in(folder);
    for (size_t i = 0; i < inside.length; i++) {
        const char *chapter = form("%s/%s", folder, (char *)inside.at[i]);
        if (*(char *)inside.at[i] != '.' && is_folder(chapter)) all_names_used(chapter, &names);
    }
    for (size_t n = 0; n < m.needs.length; n++)
        for (size_t i = 0; i < names.length; i++)
            if (after_name(names.at[i], ((Need *)m.needs.at[n])->name)) { push(&found, m.needs.at[n]); break; }
    return found;
}
/* the folder of a book that is here, for the app in FOLDER */
static const char *folder_here(const char *folder, const Manifest *m, const Book *book) {
    const char *there = form("%s/%s", folder, book->address);
    if (!real_path(there)) fail(NULL, "%s: `%s from %s`: there is no folder %s", m->file, book->name, book->address, there);
    return there;
}

/* ---- choosing versions: every version anything asks for is looked at, and the highest of each is the one used */
static const Need *found_in(const List *list, const Need *need) {
    for (size_t i = 0; i < list->length; i++)
        if (same_need(list->at[i], need)) return list->at[i];
    return NULL;
}
/* Writes package.sum for package.txt with TEXT in it, and package.txt itself: its versions are those used, so a line
 * whose version another chapter needs a higher one of is raised, and said. */
static void choose(const char *folder, const char *text) {
    const char *file = form("%s/package.txt", folder), *was = is_there(file) ? contents(file) : "";
    Manifest app = manifest_from(file, text);
    List all = {0}, whose = {0}, chosen = {0}; /* whose: for each of all, what asked for it, or NULL for the app */
    recorded = sum_of(folder);
    for (size_t i = 0; i < app.needs.length; i++) push(&all, app.needs.at[i]), push(&whose, NULL);
    for (size_t i = 0; i < app.books.length; i++) {
        const Book *book = app.books.at[i];
        List more = is_here(book->address) ? needs_beside(folder_here(folder, &app, book)) : (List){0};
        for (size_t n = 0; n < more.length; n++) push(&all, more.at[n]), push(&whose, needed(book->address, "", "", NULL, NULL));
    }
    for (size_t i = 0; i < all.length; i++) {
        const Need *need = all.at[i];
        bool seen = false;
        for (size_t j = 0; j < i && !seen; j++) seen = same_need(all.at[j], need) && !strcmp(((Need *)all.at[j])->version, need->version);
        const Replace *replace = replacement(&app, need->book);
        if (seen || (replace && *need->chapter)) continue; /* a folder in its place has its chapters beside each other */
        List more = needs_in(need, replace ? replaced(folder, replace) : fetch(need));
        for (size_t n = 0; n < more.length; n++) push(&all, more.at[n]), push(&whose, (void *)need);
    }
    for (size_t i = 0; i < all.length; i++) {
        const Need *need = all.at[i];
        if (replacement(&app, need->book)) continue;
        Need *best = (Need *)found_in(&chosen, need);
        if (best && newer(need->version, best->version) <= 0) continue;
        if (!best) push(&chosen, needed(need->book, need->chapter, need->version, NULL, NULL));
        else best->version = need->version;
        const Need *listed = found_in(&app.needs, need), *asks = whose.at[i];
        if (!listed || !asks) continue;
        text = with_need(&app, text, needed(need->book, need->chapter, need->version, NULL, NULL), listed->name);
        printf("%s is now %s: %s%s%s needs it\n", listed->name, need->version, address_of(asks), *asks->version ? " " : "", asks->version);
    }
    for (size_t i = 0; i < chosen.length; i++) {
        Need *one = chosen.at[i];
        one->hash = tree_of(kept(one), one->chapter);
    }
    write_sum(folder, chosen);
    if (strcmp(text, was)) write_file(file, text);
}

/* ---- what a program is built with, read without any fetching */
static List built;       /* of Package, the app's own first */
static const char *built_for;
void get_remembers(void) { remember(&own_cache, sizeof own_cache), remember(&recorded, sizeof recorded), remember(&fetched, sizeof fetched), remember(&built, sizeof built), remember(&built_for, sizeof built_for); }
const Package *app_package(void) { return built.length ? built.at[0] : NULL; }
List package_list(void) { return built; }

static Package *package_called(const char *book, const char *chapter) {
    for (size_t i = 1; i < built.length; i++) {
        Package *package = built.at[i];
        if (!strcmp(package->book, book) && !strcmp(package->chapter, chapter)) return package;
    }
    return NULL;
}
static void has_package(const char *book, const char *chapter, const char *version, const char *folder, bool shelf) {
    const char *where = real_path(folder);
    if (!where || package_called(book, chapter)) return;
    Package *package = take(sizeof *package);
    *package = (Package){.path = *chapter ? form("%s/%s", book, chapter) : book, .book = book, .chapter = chapter, .version = version, .folder = where, .shelf = shelf};
    push(&built, package);
}
/* the chapters of a book, the folders in it with words, that are not there yet */
static void has_chapters(const char *book, const char *folder, bool shelf) {
    List names = names_in(folder);
    for (size_t i = 0; i < names.length; i++) {
        const char *name = names.at[i], *path = form("%s/%s", folder, name);
        if (*name != '.' && is_folder(path) && is_chapter(path)) has_package(book, name, "", path, shelf);
    }
}
static void may_use(Package *package, const char *name, const Package *used) {
    push(&package->needs, (void *)used), push(&package->names, (void *)name);
}
/* what the package.txt of PACKAGE lists; ALL of it has to be there, but for a chapter, which may use only some */
static void needs_of(Package *package, const Manifest *m, bool all, const char *app) {
    package->books = m->books;
    for (size_t i = 0; i < m->needs.length; i++) {
        const Need *need = m->needs.at[i];
        const Package *used = package_called(need->book, need->chapter);
        if (used) may_use(package, need->name, used);
        else if (all) fail(NULL, "%s %s is not installed: run `def-phrase install %s` to fetch it", address_of(need), need->version, app);
    }
}
/* only reading a file, not making an app: a folder with no package.txt is a package that needs nothing */
bool reading_only;
void use_packages(const char *folder) {
    if (built_for) return;
    built_for = folder;
    Manifest m = app_manifest(folder, !reading_only);
    List sum = sum_of(folder);
    Package *own = take(sizeof *own);
    const char *whole = real_path(folder);
    *own = (Package){.path = strrchr(whole, '/') + 1, .book = "", .chapter = "", .version = "", .folder = whole};
    push(&built, own);
    for (size_t i = 0; i < m.replaces.length; i++) {
        const Replace *replace = m.replaces.at[i];
        const char *asked = replaced(folder, replace);
        if (!real_path(asked)) fail(NULL, "%s: `replace %s => %s`: there is no folder %s", m.file, replace->book, replace->folder, asked);
        bool as_a_whole = false;
        for (size_t n = 0; n < m.needs.length; n++) {
            const Need *need = m.needs.at[n];
            if (strcmp(need->book, replace->book)) continue;
            as_a_whole |= !*need->chapter;
            if (*need->chapter && !is_folder(folder_in(asked, need->chapter))) fail(NULL, "%s: %s has no chapter %s", m.file, asked, need->chapter);
            has_package(need->book, need->chapter, "", folder_in(asked, need->chapter), false);
        }
        if (as_a_whole) continue;
        if (has_defs(asked)) has_package(replace->book, "", "", asked, true);
        has_chapters(replace->book, asked, true);
    }
    for (size_t i = 0; i < m.books.length; i++) {
        const Book *book = m.books.at[i];
        if (is_here(book->address)) has_chapters(book->address, folder_here(folder, &m, book), false);
    }
    for (size_t i = 0; i < sum.length; i++) {
        const Need *one = sum.at[i];
        if (replacement(&m, one->book)) continue; /* a replaced book is only its folder */
        if (!is_folder(kept(one))) fail(NULL, "%s %s is not installed: run `def-phrase install %s` to fetch it", address_of(one), one->version, folder);
        has_package(one->book, one->chapter, one->version, folder_in(kept(one), one->chapter), false);
    }
    /* The other chapters of a book the app uses came with it. They are there to be found and named in a message, not to
     * be used: a line of package.txt says that, with a version. */
    for (size_t i = 0; i < m.needs.length; i++) {
        const Need *need = m.needs.at[i];
        if (!*need->chapter || replacement(&m, need->book)) continue;
        for (size_t s = 0; s < sum.length; s++)
            if (same_need(sum.at[s], need)) has_chapters(need->book, kept(sum.at[s]), true);
    }
    needs_of(own, &m, true, folder);
    for (size_t i = 0; i < m.books.length; i++) {
        const Book *book = m.books.at[i];
        for (size_t n = 1; n < built.length && is_here(book->address); n++) {
            const Package *chapter = built.at[n];
            if (!strcmp(chapter->book, book->address)) may_use(own, form("%s/%s", book->name, chapter->chapter), chapter);
        }
    }
    for (size_t i = 1; i < built.length; i++) {
        Package *package = built.at[i];
        const char *book = *package->chapter ? copy(package->folder, strlen(package->folder) - strlen(package->chapter) - 1) : package->folder;
        Manifest dependency = manifest_of(book, false);
        needs_of(package, &dependency, !*package->chapter && !package->shelf, folder);
        for (size_t n = 1; n < built.length && *package->chapter; n++) { /* the chapters beside it, by their own names */
            const Package *other = built.at[n];
            if (other != package && *other->chapter && !strcmp(other->book, package->book)) may_use(package, other->chapter, other);
        }
    }
}
/* the same for another folder than the app's, as if it were the first */
void use_other_packages(const char *folder) { built_for = NULL, built = (List){0}, use_packages(folder); }
/* What a file of package WHERE writes for package IN: its name there; and for a chapter not listed yet, the name it
 * would have */
const char *name_for(const Package *where, const Package *in) {
    for (size_t i = 0; i < where->needs.length; i++)
        if (where->needs.at[i] == in) return where->names.at[i];
    for (size_t i = 0; i < where->books.length; i++) {
        const Book *book = where->books.at[i];
        if (!strcmp(book->address, in->book) && *in->chapter) return form("%s/%s", book->name, in->chapter);
    }
    return in->path;
}
/* why package WHERE has no library NAME, when that is in a book it knows; NULL when it is in none */
const char *why_not_there(const Package *where, const char *name) {
    for (size_t i = 0; i < where->books.length; i++) {
        const Book *book = where->books.at[i];
        const char *rest = after_name(name, book->name);
        if (!rest) continue;
        Text chapters = {0};
        for (size_t n = 1; n < built.length; n++) {
            const Package *package = built.at[n];
            if (strcmp(package->book, book->address) || !*package->chapter) continue;
            if (after_name(rest, package->chapter)) return form("%s/%s is not listed in package.txt: `def-phrase add %s %s/%s` adds its latest version", book->name, package->chapter, built_for, book->name, package->chapter);
            add(&chapters, "%s%s/%s", chapters.length ? ", " : "", book->name, package->chapter);
        }
        return form("%s has no chapter %s%s%s", book->address, *rest ? rest : "of that name", chapters.length ? "; its chapters are " : "", chapters.length ? chapters.at : "");
    }
    return NULL;
}
/* the package a file is in: the app, for what is not in another */
const Package *package_of(const char *file) {
    const char *whole = real_path(file);
    const Package *found = NULL;
    for (size_t i = 0; whole && i < built.length; i++) {
        const Package *package = built.at[i];
        size_t length = strlen(package->folder);
        if (!strncmp(whole, package->folder, length) && whole[length] == '/' && (!found || length > strlen(found->folder))) found = package;
    }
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

/* ---- the commands */
static const char *app_name(const char *app) {
    const char *slash = strrchr(app, '/');
    return slash && slash[1] ? slash + 1 : app;
}
void install_packages(const char *folder) {
    choose(folder, contents(manifest(folder).file));
    size_t count = sum_of(folder).length;
    printf("%zu package%s\n", count, count == 1 ? "" : "s");
}
/* The need that WHAT says: `lib/random`, by the name the app gives a book, or an address, `github.com/someone/words/random`.
 * Where an address stops being the repository and is a chapter in it, git says: the longest one there is. */
static Need *meant(const Manifest *m, const char *what, bool ask) {
    for (size_t i = 0; i < m->books.length; i++) {
        const Book *book = m->books.at[i];
        const char *rest = after_name(what, book->name);
        if (!rest) rest = after_name(what, book->address);
        if (rest && is_here(book->address)) fail(NULL, "%s is the folder %s: its chapters are there, with nothing to add or remove", book->name, book->address);
        if (rest) return needed(book->address, rest, NULL, NULL, book->name);
    }
    for (const char *book = what; ask && strchr(book, '/'); book = copy(book, strrchr(book, '/') - book))
        if (copied(book, false)) return needed(book, after_name(what, book), NULL, NULL, NULL);
    return needed(what, "", NULL, NULL, NULL);
}
void add_package(const char *folder, const char *what, const char *alias) {
    Manifest m = manifest(folder);
    char *at = strchr(what, '@');
    const char *path = at ? copy(what, (size_t)(at - what)) : what;
    if (!address_ok(path)) fail(NULL, "%s is not a package address, like github.com/someone/shapes, or a chapter of a book listed in package.txt, like lib/random", path);
    if (at && !version_ok(at + 1)) fail(NULL, "%s is not a version, like v1.2.0", at + 1);
    Need *need = meant(&m, path, true);
    need->version = at ? at + 1 : latest(need->book, need->chapter);
    const char *name = need->name ? need->name : alias ? alias : short_name(need->book); /* a book that is there already keeps its name */
    if (!name_ok(name)) fail(NULL, "%s is not a name for a package: use letters, digits, - and _ (and not kernel)", name);
    for (size_t i = 0; i < m.books.length; i++) {
        const Book *book = m.books.at[i];
        if (!strcmp(book->name, name) && strcmp(book->address, need->book)) fail(NULL, "%s is the name of %s already: choose another with `--as NAME`", name, book->address);
    }
    choose(folder, with_need(&m, contents(m.file), need, name));
    printf("%s %s\nNote: a package can run C on this machine while your app compiles. Add only what you trust.\n", address_of(need), need->version);
}
void remove_package(const char *folder, const char *path) {
    Manifest m = manifest(folder);
    const Need *need = meant(&m, path, false);
    if (!found_in(&m.needs, need)) fail(NULL, "%s needs no %s", m.file, path);
    choose(folder, without_need(&m, contents(m.file), need));
    printf("removed %s\n", path);
}
/* the file a package starts in, as its `start FILE` line says (a path inside the package), or NULL */
const char *start_of(const char *folder) {
    if (!is_there(form("%s/package.txt", folder))) return NULL;
    return manifest_of(folder, true).start;
}
/* A new app: the first program of the starter book, and the chapters it uses, each at its latest version. */
void new_package(const char *folder, const char *app) {
    make_folders(folder);
    if (is_there(form("%s/package.txt", folder))) fail(NULL, "%s/package.txt is there already", folder);
    const char *name = app_name(app);
    if (!file_ok(form("%s.def", name))) fail(NULL, "%s is not a name for an app: use letters, digits, - and _", name);
    Need starter = {STARTER, "starter", latest(STARTER, "starter"), NULL, NULL};
    const char *main = form("%s/%s.def", folder, name), *story = form("%s/starter/story.txt", fetch(&starter));
    if (!is_there(main)) write_file(main, contents(story));
    List names = {0};
    names_used(story, &names);
    const char *file = form("%s/package.txt", folder), *text = form("start %s.def\n\n%s from %s\n", name, STARTER_NAME, STARTER);
    for (size_t i = 0; i < names.length; i++) {
        const char *chapter = after_name(names.at[i], STARTER_NAME);
        if (!chapter) continue;
        Manifest m = manifest_from(file, text);
        text = with_need(&m, text, needed(STARTER, chapter, latest(STARTER, chapter), NULL, NULL), STARTER_NAME);
    }
    choose(folder, text);
}
void list_packages(const char *folder) {
    use_packages(folder);
    for (size_t i = 1; i < built.length; i++) {
        const Package *package = built.at[i];
        if (!package->shelf) printf("%s\t%s\t%s\n", package->path, *package->version ? package->version : "in its folder", package->folder);
    }
}
