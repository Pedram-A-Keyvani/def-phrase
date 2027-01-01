/* Repositories: the copies of them that are kept here, and the versions in them. */
#ifndef BOOKS_H
#define BOOKS_H
#include "addresses.h"

void books_remember(void);
bool git(const char *const *arguments, const char **said);  /* whether all went well, and what it said */
bool is_book(const char *address);                          /* whether git finds one there */
const char *copy_of_book(const char *book);                 /* the newest of it, asked for once in a run; an error when git cannot reach it */
const char *latest(const char *book, const char *chapter);  /* its highest version */
const char *tags_of(const char *repository, const char *then); /* a line each: all, or those it had at the commit THEN */
const char *highest(const List *tags, const char *chapter); /* the version of a chapter, or "", among tags; NULL for none */
#endif
