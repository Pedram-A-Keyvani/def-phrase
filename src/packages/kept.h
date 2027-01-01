/* Where packages are kept, each version once. */
#ifndef KEPT_H
#define KEPT_H
#include "addresses.h"

void kept_remembers(void);
void keep_packages_in(const char *folder);              /* the app's own folder, in place of the one for all apps */
const char *new_package_folder(void);                   /* an empty one, to fill and then keep */
void keep_folder(const char *fresh, const char *as, const char *what);

const char *kept(const Need *need);                     /* where its book is, as it was at the version */
const char *fetch(const Need *need);                    /* the same, fetched when it is not there yet */
List tags_by_then(const char *folder);                  /* of char: those a book in FOLDER had by what it is at */
const char *hash_of_kept(const Need *need);             /* of what it holds */
void expect_sum(const List *sum);                       /* of Need: what package.sum recorded, to tell a tag that was moved */
#endif
