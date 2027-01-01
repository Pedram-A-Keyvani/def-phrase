/* Choosing versions. Everything that anything asks for is fetched and asked what it needs in turn, and the highest version of each is
 * the one used. */
#include <stdio.h>
#include "choose.h"
#include "edits.h"
#include "kept.h"
#include "uses.h"

typedef struct { const Need *need, *by; /* what asks for it; NULL for the app */ } Ask;
static void ask(List *asks, const Need *need, const Need *by) {
    Ask *one = take(sizeof *one);
    *one = (Ask){need, by};
    push(asks, one);
}
static void ask_all(List *asks, const List *needs, const Need *by) { each(const Need, need, needs) ask(asks, need, by); }

/* ---- everything that is asked for */
static bool asked_before(const List *asks, size_t at) {
    const Need *need = ((const Ask *)asks->at[at])->need;
    for (size_t i = 0; i < at; i++) {
        const Need *before = ((const Ask *)asks->at[i])->need;
        if (same_need(before, need) && same(before->version, need->version)) return true;
    }
    return false;
}
static List everything_asked(const char *folder, const Manifest *app) { /* of Ask */
    List asks = {0};
    ask_all(&asks, &app->needs, NULL);
    each(const Book, book, &app->books) {
        if (!is_here(book->address)) continue;
        const List needs = needs_beside(folder_here(folder, app, book));
        ask_all(&asks, &needs, needed(book->address, "", "", NULL));
    }
    for (size_t i = 0; i < asks.length; i++) { /* it grows */
        const Need *need = ((const Ask *)asks.at[i])->need;
        const Replace *replace = replacement(app, need->book);
        bool in_its_folder = replace && *need->chapter; /* its chapters are beside each other */
        if (in_its_folder || asked_before(&asks, i)) continue;
        const List needs = needs_in(need, replace ? folder_instead(folder, replace) : fetch(need));
        ask_all(&asks, &needs, need);
    }
    return asks;
}

/* ---- the highest of each */
/* a line of package.txt whose version is too low for what asks BY is raised, and said */
static const char *raised(const Manifest *app, const char *text, const Need *need, const Need *by) {
    const Need *listed = by ? found_in(&app->needs, need) : NULL;
    if (!listed) return text;
    printf("%s is now %s: %s%s%s needs it\n", listed->name, need->version, address_of(by), *by->version ? " " : "", by->version);
    return with_need(app, text, need, listed->name);
}
void choose_versions(const char *folder, const char *text) {
    const char *file = form("%s/package.txt", folder), *was = is_there(file) ? contents(file) : "";
    const Manifest app = manifest_from(file, text);
    const List before = sum_of(folder);
    expect_sum(&before);

    const List asks = everything_asked(folder, &app);
    List chosen = {0}; /* of Need */
    each(const Ask, asked, &asks) {
        const Need *need = asked->need;
        if (replacement(&app, need->book)) continue;
        Need *best = (Need *)found_in(&chosen, need);
        if (best && !is_newer(need->version, best->version)) continue;
        if (best) best->version = need->version;
        else push(&chosen, needed(need->book, need->chapter, need->version, NULL));
        text = raised(&app, text, need, asked->by);
    }
    each(Need, one, &chosen) one->hash = hash_of_kept(one);
    write_sum(folder, chosen);
    if (!same(text, was)) write_file(file, text);
}
