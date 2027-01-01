/* The resources that a file lacks, as messages name them: "the resource `lib/lists`". */
#ifndef LACKING_H
#define LACKING_H
#include "../load/texts.h"

List resources_named(const char *message); /* of char, each once: those that would fix what it says; none when it is about another thing */
#endif
