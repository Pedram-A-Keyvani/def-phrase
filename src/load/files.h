/* Which files a name under `resources` means, and how a file is named there. */
#ifndef FILES_H
#define FILES_H
#include "../inside.h"

typedef enum { AT_ITS_TOP, WITH_ITS_PARTS } Depth;
List files_in(const char *folder, Depth depth);           /* of char: its .def files, in order, without the one a package starts in */
List files_named(const Line *line, const char *name);     /* of char: what NAME means for LINE; an error when there is none */
const char *use_file(const char *from, const char *path); /* as `use_name`, for the one file itself, even in a folder */
#endif
