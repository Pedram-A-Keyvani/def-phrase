/* Values that nothing takes. */
#ifndef LOST_H
#define LOST_H
#include "../tree.h"

typedef enum { EACH_IS_SAID, THE_LAST_IS_GIVEN } Values; /* in the program's own lines; in a word's */
void none_lost(const Instance *instance, const List *lines, Values values); /* an error for one that is */
#endif
