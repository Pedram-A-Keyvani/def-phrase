/* `resources`: what a file uses, and so which entries and words its lines see. */
#ifndef RESOURCES_H
#define RESOURCES_H
#include "loading.h"

void use_resources(Page *page);                   /* takes them out of the page's lines */
void no_use(const Line *line, bool is_program);   /* `use NAME`, as it was written before, is an error */

bool uses(const Source *file, const Source *home);
bool reaches(const Entry *entry, const Line *line);
_Noreturn void fail_unused(const Line *line, const Entry *entry); /* LINE needs the resource that has ENTRY */
#endif
