/* Repositories. A copy of each, with all its tags, is kept beside the packages, and brought up to date once in a run when something
 * new is asked of it: every chapter is taken from there. */
#include "books.h"
#include "kept.h"

/* ---- git. What goes wrong it says itself */
typedef enum { SAYS_WHY, QUIETLY } Loud;
static bool git_runs(const char *const *arguments, const char **said, Loud loud) {
    List all = {0};
    push(&all, "git");
    for (; *arguments; arguments++) push(&all, (void *)*arguments);
    environment("GIT_ALLOW_PROTOCOL", "https:ssh:git:file"); /* only the usual ways of fetching */
    environment("GIT_TERMINAL_PROMPT", "0");
    int status;
    const char *text = said_by(&all, loud == QUIETLY, &status);
    if (said) *said = text;
    return !status;
}
bool git(const char *const *arguments, const char **said) { return git_runs(arguments, said, SAYS_WHY); }

/* ---- the copy of a book */
static List fetched; /* of char: the books asked for in this run */
void books_remember(void) { remember(&fetched, sizeof fetched); }
static bool is_fetched(const char *book) {
    each(const char, one, &fetched) if (same(one, book)) return true;
    return false;
}
static const char *url_of(const char *book) { return form("https://%s.git", book); }
static const char *copy_folder(const char *book) { return form("%s/%s.git", package_cache(), book); }

static bool update_copy(const char *folder) {
    const char *fetch[] = {"-C", folder, "fetch", "-q", "--prune", "origin", NULL};
    return git(fetch, NULL);
}
static bool make_copy(const char *book, const char *folder, Loud loud) {
    const char *fresh = new_package_folder();
    const char *clone[] = {"clone", "-q", "--mirror", "--", url_of(book), fresh, NULL};
    if (!git_runs(clone, NULL, loud)) { remove_folder(fresh); return false; }
    keep_folder(fresh, folder, book);
    return true;
}
bool is_book(const char *address) {
    const char *folder = copy_folder(address);
    if (is_fetched(address)) return true;
    if (is_folder(folder)) copy_of_book(address); /* it was one before: an error now is an error */
    else if (make_copy(address, folder, QUIETLY)) push(&fetched, (void *)address);
    else return false;
    return true;
}
const char *copy_of_book(const char *book) {
    const char *folder = copy_folder(book);
    if (is_fetched(book)) return folder;
    bool reached = is_folder(folder) ? update_copy(folder) : make_copy(book, folder, SAYS_WHY);
    if (!reached) fail(NULL, "git could not reach %s", url_of(book));
    push(&fetched, (void *)book);
    return folder;
}

/* ---- its versions */
typedef enum { ALL_TAGS, TAGS_BY_THEN } Which;
static List tags_in(const char *repository, Which which) { /* of char */
    const char *all[] = {"-C", repository, "tag", "--list", NULL}, *by_then[] = {"-C", repository, "tag", "--list", "--merged", "HEAD", NULL};
    const char *said;
    if (!git(which == ALL_TAGS ? all : by_then, &said)) fail(NULL, "cannot read the tags of %s", repository);
    return lines_of(said);
}
/* the version that TAG gives CHAPTER, or NULL */
static const char *version_in(const char *tag, const char *chapter) {
    const char *version = *chapter ? after_name(tag, chapter) : tag;
    return version && is_version(version) ? version : NULL;
}
const char *highest(const List *tags, const char *chapter) {
    const char *best = NULL;
    each(const char, tag, tags) {
        const char *version = version_in(tag, chapter);
        if (version && (!best || is_newer(version, best))) best = version;
    }
    return best;
}
/* the chapters that have a version, to be read: `lists, random`; NULL for none */
static const char *chapters_among(const List *tags) {
    List names = {0};
    Text out = {0};
    each(const char, tag, tags) {
        const char *version = last_name(tag);
        if (version == tag || !is_version(version)) continue;
        const char *chapter = folder_of(tag);
        bool again = false;
        each(const char, name, &names) again |= same(name, chapter);
        if (again) continue;
        push(&names, (void *)chapter);
        add(&out, "%s%s", out.length ? ", " : "", chapter);
    }
    return out.at;
}
const char *latest(const char *book, const char *chapter) {
    const List tags = tags_in(copy_of_book(book), ALL_TAGS);
    const char *best = highest(&tags, chapter), *chapters = chapters_among(&tags);
    if (!*chapter && chapters) fail(NULL, "%s has chapters, each with versions of its own: say which one, as %s/CHAPTER. They are %s", book, book, chapters);
    if (best) return best;
    if (!*chapter) fail(NULL, "%s has no version: a version is a tag like v1.0.0", book);
    fail(NULL, "%s has no chapter %s with a version%s%s", book, chapter, chapters ? "; its chapters are " : ": a version is a tag like CHAPTER/v1.0.0", chapters ? chapters : "");
}
List tags_by_then(const char *folder) { return tags_in(folder, TAGS_BY_THEN); }
