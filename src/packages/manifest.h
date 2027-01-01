/* package.txt and package.sum, read. */
#ifndef MANIFEST_H
#define MANIFEST_H
#include "addresses.h"

typedef struct { const char *book, *folder; } Replace;
typedef struct {
    const char *file;
    const char *start;    /* the file the app begins in, or NULL */
    const char *packages; /* where the app keeps its packages, or NULL */
    List books;           /* of Book */
    List needs;           /* of Need */
    List replaces;        /* of Replace */
} Manifest;
Manifest manifest_from(const char *file, const char *text);
Manifest package_manifest(const char *folder);                /* of a package, which has none when it needs nothing */
typedef enum { HAS_ONE, MAY_HAVE_NONE } Manifest_there;
Manifest app_manifest(const char *folder, Manifest_there there); /* and the app's packages are where it says from now on */
Manifest neighbour_manifest(const char *folder);              /* of an app beside this one */

const Replace *replacement(const Manifest *app, const char *book); /* NULL for none */
const char *folder_instead(const char *app, const Replace *replace);
const char *folder_here(const char *app, const Manifest *m, const Book *book); /* of a book that is a folder */

List sum_of(const char *folder);                              /* of Need: what package.sum lists */
void write_sum(const char *folder, List sum);
#endif
