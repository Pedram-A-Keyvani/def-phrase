/* What lines do with names: which read is a name's last, and whether a name is in them. */
#ifndef NAMES_H
#define NAMES_H
#include "writer.h"

void find_last_reads(Body *body);       /* marks them: `node->last` */
bool in_node(const Node *node, int n);  /* whether NODE, or a line under it, has the name */
#endif
