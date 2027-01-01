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
    if (rename(fresh, as)) fail_without(fresh, form("cannot keep %s in %s", what, package_cache()));
}

/* ---- a tag says the same for ever */
static const char *hash_in(const char *folder, const char *chapter) {
    const char *said, *ask[] = {"-C", folder, "rev-parse", form("HEAD^{commit}:%s", chapter), NULL};
    if (!git(ask, &said)) fail(NULL, "cannot read %s", folder);
    return copy(said, strcspn(said, "\r\n"));
}
const char *hash_of_kept(const Need *need) { return hash_in(kept(need), need->chapter); }
void expect_sum(const List *sum) { recorded = *sum; }
static bool tag_moved(const Need *need, const char *folder) {
    each(const Need, before, &recorded)
        if (same_need(before, need) && same(before->version, need->version) && !same(before->hash, hash_in(folder, need->chapter))) return true;
    return false;
}
static const char *was_moved(const Need *need) { return form("%s %s is not what package.sum recorded: its tag was moved", address_of(need), need->version); }

/* ---- a version */
const char *kept(const Need *need) { return form("%s/%s@%s", package_cache(), address_of(need), need->version); }
/* the book as it was at the tag, in FRESH */
static void take_out(const Need *need, const char *from, const char *fresh) {
    const char *tag = tag_of(need);
    const char *clone[] = {"clone", "-q", "--no-checkout", "--", from, fresh, NULL};
    if (!git(clone, NULL)) fail_without(fresh, form("git could not take %s", need->book));
    const char *known[] = {"-C", fresh, "rev-parse", "-q", "--verify", form("refs/tags/%s^{commit}", tag), NULL};
    if (!git(known, NULL)) fail_without(fresh, form("%s has no tag %s: push it (`git push origin %s`), or ask for another version", need->book, tag, tag));
    const char *checkout[] = {"-C", fresh, "-c", "advice.detachedHead=false", "checkout", "-q", "--detach", form("refs/tags/%s", tag), NULL};
    if (!git(checkout, NULL)) fail_without(fresh, form("%s has no version %s", address_of(need), need->version));
    if (!is_folder(folder_in(fresh, need->chapter))) fail_without(fresh, form("%s has no folder %s at its tag %s", need->book, need->chapter, tag));
}
const char *fetch(const Need *need) {
    const char *folder = kept(need);
    if (is_folder(folder)) {
        if (tag_moved(need, folder)) fail(NULL, "%s", was_moved(need));
        return folder;
    }
    const char *book = copy_of_book(need->book);
    printf("fetching %s %s\n", address_of(need), need->version);
    const char *fresh = new_package_folder();
    take_out(need, book, fresh);
    if (tag_moved(need, fresh)) fail_without(fresh, was_moved(need));
    keep_folder(fresh, folder, address_of(need));
    return folder;
}
