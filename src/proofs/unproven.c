/* Why a line under `Proofs:` is not proven: of each way through the body, what the def gives there is put in the line, and it has to
 * follow from what is known on that way. */
#include "unproven.h"
#include "through.h"

/* ---- it uses a def that is not proven */
static Word *unproven_in(const Node *node) { /* the first, or NULL */
    if (!node || !is_call(node)) return NULL;
    if (node->word->does == TREE && !usable(node->word)) return node->word;
    for (int i = 0; i < node->length; i++) {
        Word *found = unproven_in(node->at[i]);
        if (found) return found;
    }
    return NULL;
}
static const char *uses_unproven(Told told) {
    const Word *open = unproven_in(told.said);
    if (!open) open = unproven_in(told.when);
    if (!open) return NULL;
    bool each_other = open->proving && open->proving->state == BEING_PROVEN;
    return form("it uses `%s`, which is not proven%s", phrase_text(open, 0), each_other ? ": the two would only prove each other" : "");
}

/* ---- it does not hold of what the def gives */
static const char *not_in_every_way(const Word *line, Told told, const List *ways) {
    each(const Way, way, ways) {
        bool known = !way->unclear && way->gives;
        const Told of_it = told_of_what_it_gives(told, line, now.word, known ? way->gives : some_value("the result"));
        if (told_is_shown(of_it, &way->facts)) continue; /* a way that no value takes, too */
        if (way->unclear) return "what the def gives cannot be followed: say it in a line of its own at the end";
        if (!way->gives) return "the def can end and give nothing";
        return form("it can give `%s`, and nothing proven shows `%s`", spelled(way->gives), spelled_known(it_is(of_it.said)));
    }
    return NULL;
}
/* ---- or of what its places are where it ends */
static const char *not_at_every_end(Told told, int takes, const List *ways) {
    each(const Way, way, ways) {
        const Known goal = it_is(filled_in(told.said, way->names, takes));
        if (!shown_here(goal, &way->facts)) return form("nothing proven shows `%s` where the def ends", spelled_known(goal));
    }
    return NULL;
}
/* ---- or of its places alone, whatever the body does */
static const char *not_of_its_places(Word *word, Told told) {
    List facts = {0};
    know_needs(&facts, word);
    return told_is_shown(told, &facts) ? NULL : "nothing proven shows it; what whoever uses the def has to show goes over the body, further in than it";
}

static bool is_about_given(const Word *word, const Word *line, Told told) {
    return line->about_result || (!one_line(word) && says_of_itself(told.said, word) && steady(word));
}
const char *why_not_proven(Word *word, Word *line, const List *ways) {
    const Told told = told_by(line);
    if (!told.said) return "it is not one question";
    const char *unproven = uses_unproven(told);
    if (unproven) return unproven;
    if (is_about_given(word, line, told))
        return line->of_body ? "it speaks both of what the def gives and of a name in it" : not_in_every_way(line, told, ways);
    if (line->of_body) return not_so_where_it_ends(line, ways);
    if (at_the_end(told.when)) return not_at_every_end(told, word->takes, ways);
    return not_of_its_places(word, told);
}
