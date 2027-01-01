/* Words as records. */
#include "vocabulary.h"
#include "sentences.h"
#include "../load/records.h"

/* ---- its phrases, places and kinds */
static List phrases_of(const Word *word) {
    List phrases = {0};
    for (size_t n = 0; n < word->patterns.length; n++) push(&phrases, (void *)phrase_text(word, n));
    return phrases;
}
static List places_written(const Word *word) { /* not those that are given by what is around it */
    List places = {0};
    for (int n = 0; n < word->takes; n++) if (!has_bit(word->around, n)) push(&places, (void *)word->names[n]);
    return places;
}
static List places_of_lines(const Word *word) {
    List places = {0};
    for (int n = 0; n < word->takes; n++) if (has_bit(block_places(word), n)) push(&places, (void *)word->names[n]);
    return places;
}
static List kinds_given(const Word *word) {
    List gives = {0};
    each(const Version, version, &word->versions) if (version->gives) push(&gives, (void *)version->gives);
    return gives;
}
static void tell_what_it_is(Text *out, int depth, const Word *word) {
    const List phrases = phrases_of(word), places = places_written(word), holds = places_of_lines(word), gives = kinds_given(word);
    add_texts(out, depth, "phrases", &phrases);
    add_texts(out, depth, "places", &places);
    add_texts(out, depth, "holds", &holds);
    add_text(out, depth, "language", word->language);
    add_text(out, depth, "body", word->written ? "made anew" : word->does == TREE ? "sentences" : "C");
    add_text(out, depth, "sets", word->naming ? word->names[word->naming - 1] : "");
    add_truth(out, depth, "ends", word->ends);
    add_texts(out, depth, "gives", &gives);
}

/* ---- where it is written */
static const Line *first_line(const Word *word) { /* a word of more phrases has a line for each */
    return word->headers.length ? word->headers.at[0] : word->line;
}
static const char *comment_said(const Line *line) {
    const List over = comment_over(line->source->path, line->number);
    Text comment = {0};
    add(&comment, "%s", "");
    each(const char, said, &over) add(&comment, "%s%s", comment.length ? "\n" : "", said);
    return comment.at;
}
/* a line can make more words than one, for each sign as they may be: which of them this is, and how many there are */
static void tell_place(Text *out, int depth, const Program *program, const Word *word, const Line *first) {
    int before = 0, made = 0;
    each(const Word, other, &program->words) {
        const Line *line = first_line(other);
        if (!line || line->number != first->number || line->source != first->source) continue;
        before += other->number < word->number;
        made++;
    }
    add_number(out, depth, "place", before + 1);
    add_number(out, depth, "made", made);
}

/* ---- a word */
void tell_word(Text *out, int depth, const Program *program, const Word *word) {
    add_table(out, depth, form("%d", word->number));
    tell_what_it_is(out, depth + 1, word);
    const Line *first = first_line(word);
    if (!first) return;
    add_number(out, depth + 1, "line", first->number);
    add_text(out, depth + 1, "comment", comment_said(first));
    tell_place(out, depth + 1, program, word, first);
}
void tell_own_word(Text *out, int depth, const Word *word, int uses, int *said) {
    static const List none;
    add_list(out, depth, "headers");
    each(const Line, header, &word->headers) add_number(out, depth + 1, "", header->number);
    if (uses != USES_NOT_COUNTED) add_number(out, depth, "uses", uses);
    add_text(out, depth, "origin", word->line->words_of ? "made by a line" : word->within ? "inside another" : "written");
    tell_block(out, depth, word->does == TREE ? &word->line->below : &none); /* sentences, not C */
    tell_sentences(out, depth, "sentences", word->body ? &word->body->lines : &none, said);
}
