/* Where a sentence is in the file. It may be one of several in its line, or go over several: its pieces say what of it is in each. */
#include "pieces.h"

enum { MARGIN = 4 }; /* under a line that is shown, which is as far in */
Carets carets_of(const char *note) {
    const Carets none = {.rest = note};
    if (!note) return none;
    size_t blank = strspn(note, " "), carets = strspn(note + blank, "^");
    const char *end = note + blank + carets;
    if (blank < MARGIN || !carets || (*end && *end != '\n')) return none;
    return (Carets){blank - MARGIN + 1, carets, *end ? end + 1 : NULL};
}

static const Piece *piece_at(const List *pieces, int at) { /* the last that starts at AT or before */
    const Piece *found = NULL;
    each(const Piece, piece, pieces) if (piece->from <= at) found = piece;
    return found;
}
/* with no carets, a sentence that is one of several in its line is told by its own letters */
static Spot spot_of_sentence(const Line *line) {
    const Piece *first = line->pieces.at[0], *next = line->pieces.length > 1 ? line->pieces.at[1] : NULL;
    int length = next ? (int)strlen(first->of) - first->at : (int)strlen(line->text);
    bool is_whole = !first->at && first->of[length] && !first->of[length + 1]; /* but for its dot */
    if (is_whole) return (Spot){.number = first->number};
    return (Spot){first->number, letters_in(first->of, first->at) + 1, letters_in(first->of + first->at, length)};
}
Spot spot_in_file(const Line *line, const Carets *carets) {
    if (!line->pieces.length) return (Spot){line->number, carets->column, carets->letters};
    if (!carets->column) return spot_of_sentence(line);
    int at = byte_of(line->text, carets->column);
    const Piece *piece = piece_at(&line->pieces, at);
    if (!piece) piece = line->pieces.at[0];
    return (Spot){piece->number, letters_in(piece->of, piece->at + at - piece->from) + 1, carets->letters};
}

static const Piece *told_piece(const Line *told, const Piece *piece) { /* the one of the sentence as it is told that has the same letters */
    const Piece *found = NULL;
    each(const Piece, one, &told->pieces) if (one->of == piece->of && one->at <= piece->at) found = one;
    return found;
}
const char *carets_told(const Line *line, const char *note) {
    const Carets carets = carets_of(note);
    if (!carets.column) return note;
    int at = byte_of(line->text, carets.column);
    const Piece *piece = piece_at(&line->pieces, at), *told = piece ? told_piece(line->told, piece) : NULL;
    if (!told) return note;
    int there = told->from + (piece->at + at - piece->from) - told->at;
    return form("%*s%s", letters_in(line->told->text, there) + MARGIN, "", note + strspn(note, " "));
}
