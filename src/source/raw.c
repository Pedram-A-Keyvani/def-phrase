/* The lines of a file as they stand, and which of them are comments.
 *
 *     A comment is plain lines with three marks or more under them: === under what the file is, at its top,
 *     and --- under any other.
 *     ------------------------
 *
 * It goes up from its marks to an empty line, or to a line less indented than it, or to a title: `Proofs:` over a comment is no part of it. */
#include "raw.h"

/* ---- lines, each without the blanks at its end */
static Raw *next_raw(Raws *raws) {
    if (raws->length == raws->room) {
        raws->room = raws->room ? 2 * raws->room : 256;
        Raw *more = take(raws->room * sizeof *more);
        if (raws->length) memcpy(more, raws->at, raws->length * sizeof *more);
        raws->at = more;
    }
    return &raws->at[raws->length];
}
static bool is_blank(char c) { return c == ' ' || c == '\t'; }
static Raw raw_of(const char *line, size_t length) {
    while (length && (is_blank(line[length - 1]) || line[length - 1] == '\r')) length--;
    size_t indent = 0;
    while (indent < length && is_blank(line[indent])) indent++;
    return (Raw){.text = copy(line, length), .indent = indent};
}

/* ---- comments */
static char marks_line(const Raw *raw) { /* `=` or `-`, or 0 */
    const char *text = said_by_raw(raw);
    if (*text != '=' && *text != '-') return 0;
    size_t count = strspn(text, *text == '=' ? "=" : "-");
    return count >= 3 && !text[count] ? *text : 0;
}
bool is_title(const char *text) { /* `Proofs:` */
    size_t small = *text >= 'A' && *text <= 'Z' ? strspn(text + 1, "abcdefghijklmnopqrstuvwxyz") : 0;
    return small && same(text + 1 + small, ":");
}
static bool may_be_over(const Raw *raw) { return !is_empty(raw) && !raw->comment; }
static int top_of_comment(const Raws *raws, int indent) {
    int top = raws->length;
    for (; top; top--) {
        const Raw *above = &raws->at[top - 1];
        bool title = above->indent && is_title(said_by_raw(above));
        if (!may_be_over(above) || title || above->indent < indent) break;
    }
    return top;
}
/* right under a header and further in than the marks: what is said of the word */
static int after_what_is_said(const Raws *raws, int top, int indent) {
    const Raw *above = top ? &raws->at[top - 1] : NULL;
    if (!above || !may_be_over(above) || above->indent >= indent) return top;
    while (top < raws->length && raws->at[top].indent > indent) top++;
    return top;
}
static void mark_comment(const char *path, Raws *raws) { /* over the last line, which has the marks */
    Raw *marks = &raws->at[raws->length];
    const char *text = said_by_raw(marks);
    const Line here = {.file = path, .text = text, .number = raws->length + 1, .indent = marks->indent};
    int top = after_what_is_said(raws, top_of_comment(raws, marks->indent), marks->indent);
    if (top == raws->length) fail(&here, "--- under nothing: write the comment on the lines over it");
    for (int i = 0; *text == '=' && i < top; i++)
        if (may_be_over(&raws->at[i])) fail(&here, "=== is under what the file is, at its top: write --- under any other comment");
    for (int i = top; i <= raws->length; i++) raws->at[i].comment = true;
}
Raws raw_lines(const char *path, const char *text, size_t length) {
    Raws raws = {0};
    for (const char *line = text, *end = text + length, *next; line < end; line = next) {
        const char *stop = memchr(line, '\n', end - line);
        next = stop ? stop + 1 : end;
        if (!stop) stop = end;
        if (memchr(line, 0, stop - line)) fail(NULL, "%s, line %d: a zero byte", path, raws.length + 1);
        Raw *raw = next_raw(&raws);
        *raw = raw_of(line, stop - line);
        if (marks_line(raw)) mark_comment(path, &raws);
        raws.length++;
    }
    return raws;
}

/* ---- the comments of a file, by the number of a line, from 1. The file that was asked for last is kept */
static const char *path_read;
static Raws raw_read;
void raw_remembers(void) { remember(&path_read, sizeof path_read), remember(&raw_read, sizeof raw_read); }
static const Raws *raws_of(const char *path) {
    static const Raws none;
    if (path_read && same(path_read, path)) return &raw_read;
    size_t length;
    const char *text = bytes_of(path, &length);
    if (!text) return &none;
    raw_read = raw_lines(path, text, length), path_read = copy(path, strlen(path));
    return &raw_read;
}
/* the lines of the comment just over a line, without their indentation: what its writer says the line is */
List comment_over(const char *path, int number) {
    const Raws *raws = raws_of(path);
    List comment = {0};
    int marks = number - 2;
    if (marks < 0 || marks >= raws->length || !raws->at[marks].comment || !marks_line(&raws->at[marks])) return comment;
    int top = marks;
    while (top && raws->at[top - 1].comment && !marks_line(&raws->at[top - 1])) top--;
    for (int i = top; i < marks; i++) push(&comment, (void *)(raws->at[i].text + raws->at[marks].indent));
    return comment;
}
bool comment_after(const char *path, int number) {
    const Raws *raws = raws_of(path);
    return number > 0 && number < raws->length && raws->at[number].comment;
}
bool comment_under(const char *path, int number) { /* and further in */
    return comment_after(path, number) && raw_read.at[number].indent > raw_read.at[number - 1].indent;
}
