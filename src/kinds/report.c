/* What was worked out, to be read: `def-phrase kinds`. */
#include "../tree.h"

static const char *names_of(Kinds kinds) {
    static const char *const names[] = {"nothing", "bool", "int", "float", "text", "list", "table", "range", "stream"}; /* each at its bit, from NOTHING on */
    if (!kinds) return "never reached";
    if (kinds == ANY) return "any value";
    Text out = {0};
    for (size_t k = 0; k < sizeof names / sizeof *names; k++) if (kinds & (NOTHING << k)) add(&out, "%s%s", out.length ? " or " : "", names[k]);
    return out.at;
}
/* its phrase, with the kinds it is for, and what it gives */
static void add_word(Text *out, const Instance *instance) {
    const Tokens *phrase = instance->word->patterns.at[0];
    for (int t = 0, n; t < phrase->length; t++) {
        const char *text = phrase->at[t].text, *space = t ? " " : "";
        if (is_slot(text, &n)) add(out, "%s(%s)", space, names_of(instance->given[n]));
        else add(out, "%s%s", space, text);
    }
    add(out, "  gives %s\n", instance->result ? names_of(instance->result) : "never");
}
char *report(const Types *types) {
    Text out = {0};
    each(const Instance, instance, &types->instances) {
        if (instance->word) add_word(&out, instance);
        else add(&out, "the program\n");
        const Scope *scope = &instance->body->scope;
        for (size_t n = scope->parameters; n < scope->names.length; n++) {
            const Global *global = global_of(scope, n);
            add(&out, "    %s: %s\n", (char *)scope->names.at[n], names_of(global ? global->kinds : instance->variables[n]));
        }
    }
    return out.at;
}
