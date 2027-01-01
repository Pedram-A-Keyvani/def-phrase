/* Values that nothing takes. The value said last is what a word gives, so one before it in the same block is lost; and so is one in
 * the lines a word holds, which are only done. */
#include "lost.h"

/* whether a line says a value, itself or in the lines under its question */
static bool says_value(const Instance *instance, const Statement *line) {
    if (!line->question) return kinds_of(instance, line->node) & ~NOTHING;
    each(const Statement, under, &line->block) if (says_value(instance, under)) return true;
    return false;
}
/* a line that surely gives a value, itself or under its question; or NULL */
static const Statement *value_in(const Instance *instance, const List *lines) {
    each(const Statement, line, lines) {
        if (line->question) {
            const Statement *under = value_in(instance, &line->block);
            if (under) return under;
            continue;
        }
        Kinds kinds = kinds_of(instance, line->node);
        if (kinds && !(kinds & NOTHING)) return line;
    }
    return NULL;
}
static void none_lost_under(const Instance *instance, const Statement *line, Values values) {
    const Node *node = line->node;
    for (int n = 0; node && is_call(node) && n < node->length; n++) {
        const Node *held = node->at[n];
        if (!held) continue;
        none_lost(instance, &held->block, values);
        bool only_done = held->what == BLOCK && held != line_before(line);
        const Statement *lost = only_done ? value_in(instance, &held->block) : NULL;
        if (lost) fail(lost->line, "nothing takes this value: what is under `%s` is done, and gives nothing. Say each value with its question, `;` between them, or do something with it", line->line->text);
    }
}
void none_lost(const Instance *instance, const List *lines, Values values) {
    const Statement *said = NULL;
    each(const Statement, line, lines) {
        none_lost(instance, &line->block, values);
        none_lost_under(instance, line, values);
        if (values == EACH_IS_SAID || !says_value(instance, line)) continue;
        if (said) fail(said->line, "this value may be lost, as the sentence at line %d says another: put `;` between the two when only one of them holds, or end the word with this one", line->line->number);
        said = line;
    }
}
