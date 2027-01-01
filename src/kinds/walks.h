/* Going through lines, and all that is under them. */
#ifndef WALKS_H
#define WALKS_H
#include "../tree.h"

List words_of_program(const Program *program); /* of Word: as they are defined, then those made for one use */
typedef enum { THE_RESULT, THE_END } Said;     /* `the result` and `it ends`, which only `Proofs:` may say */
const Word *said_in(const List *lines, Said what, const Line **where); /* NULL when none says it */
#endif
