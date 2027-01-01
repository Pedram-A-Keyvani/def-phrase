/* What chapters use, as the `resources` of their files say, and which folders are chapters. */
#ifndef USES_H
#define USES_H
#include "manifest.h"

List names_used_by(const char *file);                        /* of char: each once */
List needs_in(const Need *need, const char *where);          /* of Need: what it uses, with its book in the folder WHERE */
List needs_beside(const char *folder);                       /* of Need: what the chapters of an app beside this one use of other books */
bool has_defs(const char *folder);
#endif
