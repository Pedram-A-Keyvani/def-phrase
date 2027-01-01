/* What is asked for: a chapter of a book, or a whole package, at a version. */
#ifndef ADDRESSES_H
#define ADDRESSES_H
#include "../inside.h"
#include "../load/texts.h"

typedef struct {
    const char *book, *chapter; /* the address of a repository, and a folder in it; "" for a whole package */
    const char *version;
    const char *hash;           /* of what it holds, as package.sum has it */
    const char *name;           /* what the package that needs it calls it */
} Need;
Need *needed(const char *book, const char *chapter, const char *version, const char *name);
bool same_need(const Need *a, const Need *b);            /* whatever their versions */
const Need *found_in(const List *needs, const Need *need);
const char *address_of(const Need *need);                /* for a message: the book, with the chapter */
const char *tag_of(const Need *need);
const char *folder_in(const char *book, const char *chapter);

bool is_address(const char *text);                       /* github.com/someone/words */
bool is_here(const char *address);                       /* `../bmi`: a folder, whose chapters have no versions */
bool is_package_file(const char *text), is_package_name(const char *text);
const char *short_name(const char *address);             /* what an app calls it, unless it says another name */

bool is_version(const char *text);                       /* v1.2.0 */
bool is_newer(const char *version, const char *than);

/* ---- the files packages are told in: a line a thing, in words */
List lines_of(const char *text);                         /* of char */
List words_of(const char *line);                         /* of char */
bool is_indented(const char *line);
void write_file(const char *path, const char *text);
#endif
