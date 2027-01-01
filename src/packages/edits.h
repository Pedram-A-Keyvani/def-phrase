/* The text of package.txt with a line changed. */
#ifndef EDITS_H
#define EDITS_H
#include "manifest.h"

const char *with_need(const Manifest *m, const char *text, const Need *need, const char *book_name);
const char *without_need(const Manifest *m, const char *text, const Need *need);
#endif
