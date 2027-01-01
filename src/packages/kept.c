/* Where packages are kept, each version once: in ~/.def-phrase/pkg/ADDRESS/CHAPTER@VERSION, for every app, or in the folder that the
 * app says. Each is filled beside them, and gets its name when it is whole, so a run that stops half way leaves none that is not. */
#include <stdio.h>
#include <stdlib.h>
#include "kept.h"
#include "books.h"

static const char *own_folder; /* of the app, from `packages in FOLDER`; NULL without one */
static List recorded;          /* of Need: package.sum as it was */
void kept_remembers(void) { remember(&own_folder, sizeof own_folder), remember(&recorded, sizeof recorded); }

/* ---- the folder of all */
void keep_packages_in(const char *folder) { own_folder = folder; }
const char *package_cache(void) {
    if (own_folder) return own_folder;
    const char *set = slashed(getenv("DEF_PHRASE_PKG")), *home = home_folder();
    if (set) return set;
    if (!home) fail(NULL, "there is no HOME folder: set DEF_PHRASE_PKG");
    return form("%s/.def-phrase/pkg", home);
}
const char *new_package_folder(void) {
    make_folders(package_cache());
    const char *fresh = new_folder(form("%s/.new-", package_cache()));
    if (!fresh) fail(NULL, "cannot make a folder in %s", package_cache());
    return fresh;
}
static _Noreturn void fail_without(const char *fresh, const char *why) {
    remove_folder(fresh);
    fail(NULL, "%s", why);
}
void keep_folder(const char *fresh, const char *as, const char *what) {
    make_folders(folder_of(as));
    if (!rename(fresh, as)) return;
    if (!is_folder(as)) fail_without(fresh, form("cannot keep %s in %s", what, package_cache()));
    remove_folder(fresh); /* another def-phrase kept the same one meanwhile */
}

/* ---- a tag says the same for ever: the hash of a version is written beside what it holds, and the tags there were by then */
static const char *hash_file(const char *folder) { return form("%s/.hash", folder); }
static const char *tags_file(const char *folder) { return form("%s/.tags", folder); }
static bool is_kept(const char *folder) { return is_there(hash_file(folder)); }
static const char *hash_in(const char *folder) { size_t length; return bytes_of(hash_file(folder), &length); }
List tags_by_then(const char *folder) {
    size_t length;
    const char *written = bytes_of(tags_file(folder), &length);
    return lines_of(written ? written : tags_of(folder, "HEAD")); /* a folder that is not kept here is a repository */
}
const char *hash_of_kept(const Need *need) { return hash_in(kept(need)); }
void expect_sum(const List *sum) { recorded = *sum; }
static bool tag_moved(const Need *need, const char *folder) {
    each(const Need, before, &recorded)
        if (same_need(before, need) && same(before->version, need->version) && !same(before->hash, hash_in(folder))) return true;
    return false;
}
static const char *was_moved(const Need *need) { return form("%s %s is not what package.sum recorded: its tag was moved", address_of(need), need->version); }

/* ---- a version */
const char *kept(const Need *need) { return form("%s/%s@%s", package_cache(), address_of(need), need->version); }
static const char *what_git_has(const char *copy_of, const char *name) { /* the hash of NAME there, or NULL */
    const char *said, *ask[] = {"-C", copy_of, "rev-parse", "-q", "--verify", name, NULL};
    return git(ask, &said) ? copy(said, strcspn(said, "\r\n")) : NULL;
}
/* the files of the book as it was at the tag, in FRESH: written from the copy, and without one of their own, so it is quick, and
 * whoever brings the copy up to date meanwhile is not in the way */
static void take_out(const Need *need, const char *from, const char *fresh) {
    const char *tag = tag_of(need), *commit = what_git_has(from, form("refs/tags/%s^{commit}", tag)), *index = form("%s/.index", fresh);
    if (!commit) fail_without(fresh, form("%s has no tag %s: push it (`git push origin %s`), or ask for another version", need->book, tag, tag));
    const char *hash = what_git_has(from, form("%s:%s", commit, need->chapter));
    if (!hash) fail_without(fresh, form("%s has no folder %s at its tag %s", need->book, need->chapter, tag));
    const char *files[] = {"--git-dir", from, "--work-tree", fresh, "read-tree", "--reset", "-u", commit, NULL};
    environment("GIT_INDEX_FILE", index); /* what git knows of the files there: the copy has one only */
    bool taken = git(files, NULL);
    environment("GIT_INDEX_FILE", NULL);
    remove(index);
    if (!taken) fail_without(fresh, form("git could not take %s %s", address_of(need), need->version));
    const char *tags = tags_of(from, commit);
    write_whole(tags_file(fresh), tags, strlen(tags));
    write_whole(hash_file(fresh), hash, strlen(hash));
}
const char *fetch(const Need *need) {
    const char *folder = kept(need);
    if (is_kept(folder)) {
        if (tag_moved(need, folder)) fail(NULL, "%s", was_moved(need));
        return folder;
    }
    const char *book = copy_of_book(need->book);
    printf("fetching %s %s\n", address_of(need), need->version);
    const char *fresh = new_package_folder();
    take_out(need, book, fresh);
    if (tag_moved(need, fresh)) fail_without(fresh, was_moved(need));
    if (is_folder(folder) && !is_kept(folder)) remove_folder(folder); /* as an older def-phrase kept it */
    keep_folder(fresh, folder, address_of(need));
    return folder;
}
