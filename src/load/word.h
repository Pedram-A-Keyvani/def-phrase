/* A word: its first line, what is said of it, its phrases and its body. */
#ifndef WORD_H
#define WORD_H
#include "loading.h"

/* a word's first line, `LANGUAGE PHRASE`, with the words that stand before the language */
typedef struct {
    Entry *language;  /* NULL when the line is not of a word */
    const char *text; /* from the language on */
    const char *phrase;
    List modifiers;   /* of Word */
} Header;
Header header_of(Page *page, const Line *line);
bool begins_word(Loading *loading, const Line *line);

void read_word(Page *page, const Header *header); /* the line being read, and the body under it, or under those after it */
void none_open(Page *page);                       /* no word waits for its body: an error when one does */
void finish_unwritten(Page *page);                /* the words whose bodies def-phrase writes */
void one_meaning(const Program *program);         /* an error for a line over a body that is a flag and a question too */
#endif
