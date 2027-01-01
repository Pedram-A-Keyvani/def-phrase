/* Facts: what a hook says of a word or of a line, `WORD["ends"] is true`. */
#ifndef FACTS_H
#define FACTS_H
#include "loading.h"

typedef struct {
    const char *fact, *value;
    bool adding;      /* `add VALUE to NAME["FACT"]` */
    const Line *line; /* where the hook says it */
} Said;

Tokens fact_tokens(const Line *line);
bool fact_said(const Line *line, const Slot *slot, const char *const *took, Said *said); /* false when the line is something else */
bool only_facts(const Slot *slot);                                                       /* nothing runs for such a hook */
void do_fact(Hook *hook, const Said *said);                                              /* what the kernel does for it */

int place_called(const Word *word, const char *name);                  /* 1 + the place, or 0 */
bool set_fact(Word *word, const char *field, const char *value);       /* false when there is no such fact, or it cannot be so */
void add_to_fact(Word *word, const char *field, const char *value);    /* one more item of a fact that is a list */
#endif
