/* What is written under a word's first line. */
#ifndef PARTS_H
#define PARTS_H
#include "loading.h"

#define PROOFS "proofs" /* the one title the kernel reads the lines of */
typedef struct {
    List flags, needs; /* of Line: what is said of the word; the questions whoever uses it shows first */
    List body;         /* of Line */
    List titled;       /* of Titled: what goes last, under titles */
} Parts;
typedef enum { HAS_NO_BODY, HAS_BODY } Has;
Parts parts_of(Loading *loading, const Line *header, Has has);
Line *without_flag(const Line *header, const Line *flag);
#endif
