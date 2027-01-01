/* Entries: what a library declares, a `language`, a `statement` or a `mistake`. */
#ifndef ENTRIES_H
#define ENTRIES_H
#include "loading.h"

bool declares(Loading *loading, Line *line); /* whether LINE declares an entry, which is then known */
void known_as(Loading *loading, Entry *entry); /* the entry goes under its name, for the lines that say it and for messages */

/* A NULL line asks among all entries, to say which file a line wants. */
Entry *language_of(Loading *loading, const Line *line, const char *text, const char **rest); /* the one TEXT starts with, the longest name first */
Entry *written_by(Loading *loading, const Line *from, const char *kind, Line *line, Hook *hook); /* the one LINE is written as; the hook gets what its names took */
Entry *entry_named(Loading *loading, const char *kind, const char *name);
#endif
