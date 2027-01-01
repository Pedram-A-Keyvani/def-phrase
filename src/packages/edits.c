/* The text of package.txt with a line changed, and everything else a person wrote there as it was. */
#include "edits.h"

/* whether a line that is not indented is `NAME from BOOK` */
static bool names_book(const List *words, const char *book) { return words->length >= 3 && same(words->at[1], "from") && same(words->at[2], book); }

typedef struct {
    const Need *need;
    const char *line;  /* what says it */
    int wide;          /* the versions of a book's chapters are in a column */
    bool written;
} Edit;
static const char *chapter_line(const Edit *edit, const char *chapter, const char *version) { return form("    %-*s  %s", edit->wide, chapter, version); }
static int widest_chapter(const Manifest *m, const Need *need) {
    size_t wide = strlen(need->chapter);
    each(const Need, other, &m->needs) if (same(other->book, need->book) && strlen(other->chapter) > wide) wide = strlen(other->chapter);
    return wide;
}
/* a line of the book, as it is now */
static const char *book_changed(Edit *edit, const char *line, const List *words) {
    if (!*edit->need->chapter) { edit->written = true; return edit->line; }
    bool whole = words->length == 4; /* `NAME from BOOK VERSION`: its chapters have the versions now */
    return whole ? form("%s from %s", (char *)words->at[0], edit->need->book) : line;
}
static const char *chapter_changed(Edit *edit, const char *line, const List *words) {
    if (words->length != 2) return line;
    if (!same(words->at[0], edit->need->chapter)) return chapter_line(edit, words->at[0], words->at[1]);
    edit->written = true;
    return edit->line;
}

/* NEED at its version: in its line when it is listed, else after the others of its book, or with a line for the book when that is new */
const char *with_need(const Manifest *m, const char *text, const Need *need, const char *book_name) {
    Edit edit = {.need = need, .wide = widest_chapter(m, need)};
    bool chapter = *need->chapter, in_book = false;
    edit.line = chapter ? chapter_line(&edit, need->chapter, need->version) : form("%s from %s %s", book_name, need->book, need->version);

    const List lines = lines_of(text);
    List out = {0};
    size_t after = 0; /* the lines of its book */
    each(const char, line, &lines) {
        const List words = words_of(line);
        bool heading = words.length && !is_indented(line);
        if (heading) in_book = names_book(&words, need->book);
        if (!in_book || !words.length) { push(&out, (void *)line); continue; }
        push(&out, (void *)(heading ? book_changed(&edit, line, &words) : chapter_changed(&edit, line, &words)));
        after = out.length;
    }
    if (!edit.written && !after) {
        if (chapter && out.length && m->books.length) push(&out, "");
        if (chapter) push(&out, form("%s from %s", book_name, need->book));
        after = out.length;
    }

    Text whole = {0};
    for (size_t i = 0; i <= out.length; i++) {
        if (i == after && !edit.written) add(&whole, "%s\n", edit.line);
        if (i < out.length) add(&whole, "%s\n", (char *)out.at[i]);
    }
    return whole.at;
}

/* and its book goes with it when nothing else is taken from there */
const char *without_need(const Manifest *m, const char *text, const Need *need) {
    bool others = false, in_book = false;
    each(const Need, other, &m->needs) others |= same(other->book, need->book) && !same_need(other, need);
    Text out = {0};
    add(&out, "%s", "");
    const List lines = lines_of(text);
    each(const char, line, &lines) {
        const List words = words_of(line);
        bool heading = words.length && !is_indented(line);
        if (heading) in_book = names_book(&words, need->book);
        bool goes = in_book && words.length && (heading ? !others : same(words.at[0], need->chapter));
        if (!goes) add(&out, "%s\n", line);
    }
    return out.at;
}
