/* Which language reads what: a word's body, a file's own lines, a command. */
#ifndef LANGUAGES_H
#define LANGUAGES_H
#include "loading.h"

Entry *reader_of(Loading *loading, const Source *file);  /* of its own lines: the one with `hook lines` that it uses, or NULL */
Entry *reader_of_body(Loading *loading, const Word *word, Entry *language);
void lines_reader(Loading *loading, const Source *file); /* the program's lines are read by that one */
void commands_of(Loading *loading);                      /* the program's: those of each language it uses, that of its own lines first */
void lay_out(Page *page);                                /* a language the file uses may lay out its lines before they are read */
#endif
