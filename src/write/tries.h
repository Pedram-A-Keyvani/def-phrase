/* TRY: what may go wrong runs in a function of its own. */
#ifndef TRIES_H
#define TRIES_H
#include "writer.h"

const char *try_run(Writer *w, Node *node);          /* C that runs NODE: true when nothing went wrong */
const char *framed(const Writer *w, const char *body); /* BODY with the frame for what it holds, when it holds anything */
#endif
