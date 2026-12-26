/* What the compiler's files have of each other and the C of hooks does not see: a name here is never one
 * a library's C cannot have. */
#ifndef INSIDE_H
#define INSIDE_H
#include "def-phrase.h"

/* memory.c */
/* What WORK gives, with nothing of what it did left, as `tried`, but an error there is an error: said, and the end of it all. */
const char *apart(const char *(*work)(void *), void *given);
void source_remembers(void), kinds_remember(void), get_remembers(void), hooks_remember(void);
/* hooks.c: the C of hooks, in the compiler itself */
const char *hooks_of(const char *source, const char *folder, const char *numbers);
HookFunction hook_function(const char *hooks, int number);
typedef struct { const char *hash; int number; HookFunction function; } BuiltIn;
extern const char *const built_home; /* the kernel's folder, for a compiler that is not in it */
void done_by_latest(int *count, char ***arguments);
const char *this_compiler(void); /* what starts it */
/* home.c: the files the compiler carries inside it */
typedef struct { const char *name; const unsigned char *at; size_t length; } Packed;
extern const Packed packed[]; /* make writes it, with pack.c */
const char *home_name(void);
/* system.c: all that is asked of the system */
bool is_there(const char *path);
const char *own(const char *path);
void write_whole(const char *path, const void *from, size_t length);
void make_folders(const char *path);
const char *new_folder(const char *start);
void remove_folder(const char *path);
int start(const List *arguments, const char *said, const char *errors);
const char *said_by(const List *arguments, bool quiet, int *status);
void environment(const char *name, const char *value);
_Noreturn void become(const List *arguments);
#endif
