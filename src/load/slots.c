/* Hooks in C: compiled when one is first needed, and run. */
#include <string.h>
#include "slots.h"
#include "texts.h"
#include "told.h"

Slot *slot_of(Loading *loading, Line *line, const char *name, const char **arguments) {
    if (!line->below.length) fail(line, name ? "a hook needs its def-phrase below it" : "a hook needs its C below it");
    Slot *slot = take(sizeof *slot);
    *slot = (Slot){.code = line, .name = name, .arguments = arguments};
    if (!name) push(&loading->pending, slot);
    return slot;
}

/* the lines as C, each with where it is in its file */
static void add_code(Text *out, const List *lines) {
    each(Line, line, lines) {
        add(out, "#line %d \"%s\"\n%*s%s\n", line->number, line->file, line->indent, "", line->text);
        add_code(out, &line->below);
    }
}
/* the SLOTS of one FILE, compiled together after the C they share, with the file's folder where `#include "..."` looks */
static void compile_together(const Source *file, const List *slots) {
    Text source = {0}, numbers = {0};
    add(&source, "#include \"def-phrase.h\"\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n");
    each(Line, shared, &file->hook_c) add_code(&source, &shared->below);
    each(Slot, slot, slots) {
        add(&numbers, " %d", slot->code->number);
        add(&source, "void HOOK(%d)(Hook *self) {\n", slot->code->number);
        add_code(&source, &slot->code->below);
        add(&source, "}\n");
    }
    const char *hooks = hooks_of(source.at, folder_of(file->path), numbers.at);
    each(Slot, slot, slots) {
        slot->function = hook_function(hooks, slot->code->number);
        if (!slot->function) fail(slot->code, "the hook did not compile");
    }
}
static void compile_pending(Loading *loading) {
    List pending = loading->pending;
    loading->pending = (List){0};
    while (pending.length) { /* a file at a time */
        const Source *file = ((Slot *)pending.at[0])->code->source;
        List its = {0}, rest = {0};
        each(Slot, slot, &pending) push(slot->code->source == file ? &its : &rest, slot);
        compile_together(file, &its);
        pending = rest;
    }
}

HookFunction function_of(Loading *loading, Slot *slot) {
    if (!slot) return NULL;
    if (!slot->function) compile_pending(loading);
    return slot->function;
}
void run_slot(Loading *loading, Slot *slot, Hook *hook) {
    if (!slot) return;
    if (slot->name) run_told(loading, slot, hook);
    else function_of(loading, slot)(hook);
}
