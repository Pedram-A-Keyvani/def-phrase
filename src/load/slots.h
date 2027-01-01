/* Hooks in C: compiled when one is first needed, and run. */
#ifndef SLOTS_H
#define SLOTS_H
#include "loading.h"

Slot *slot_of(Loading *loading, Line *line, const char *name, const char **arguments); /* NAME: NULL for C */
HookFunction function_of(Loading *loading, Slot *slot); /* its C, for the kernel to call after loading; NULL for no slot */
void run_slot(Loading *loading, Slot *slot, Hook *hook); /* does nothing for no slot */
#endif
