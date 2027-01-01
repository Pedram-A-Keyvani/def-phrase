/* Where a sentence is in the file. */
#ifndef PIECES_H
#define PIECES_H
#include "letters.h"

/* A note may start with a line of carets under a part of the sentence:
 *     say the som of nums
 *             ^^^                */
typedef struct { int column, letters; /* from 1, and how many; 0 for none */ const char *rest; /* of the note after them, or NULL */ } Carets;
Carets carets_of(const char *note);

typedef struct { int number, column, letters; } Spot; /* the line of the file, and the letters in it; 0 for all of it */
Spot spot_in_file(const Line *line, const Carets *carets);
const char *carets_told(const Line *line, const char *note); /* with them under the sentence as it is told */
#endif
