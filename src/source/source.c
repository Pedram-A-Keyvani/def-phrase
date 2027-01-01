/* A file becomes lines, and a line becomes tokens.
 *
 *     each line as it stands, and which are comments                                     raw.c
 *     a line is under the one above it that is less indented                             here
 *     when someone reads it as def-phrase, it is taken apart: words, numbers, marks      tokens.c
 *     and the signs that words of this file write beside a value, `√NUMBER`              signs.c
 *     what is wrong with one is told a person, or a tool                                 fails.c, record.c
 *     where a sentence is in the file, when it is not a line of its own                  pieces.c
 *     and which resources would fix it                                                   lacking.c
 *
 * A line is under another when its indentation starts with that line's and goes on: any number of spaces or tabs, or both, as long as
 * the lines of a block are indented alike. Two blocks may be under the header of a word: those further in say something of the word, and
 * the rest are its body. */
#include <errno.h>
#include "raw.h"
#include "signs.h"
#include "fails.h"

enum { DEEPEST = 40 };
typedef struct { const char *at; int length; } Margin; /* the indentation of a line */
typedef struct {
    List top;                    /* the lines that are under none */
    int depth;
    Line *open[DEEPEST];         /* the last line at each depth: the next may be under it */
    Line *first[DEEPEST + 1];    /* the first line of the block at each depth, or NULL */
    Margin margin[DEEPEST + 1];
    Line *only_said;             /* a word whose body is a comment, still to write, under what is said of it: */
    size_t said;                 /* so many lines */
} Blocks;

/* ---- indentation */
static bool starts_margin(Margin start, Margin margin) { return start.length < margin.length && !memcmp(start.at, margin.at, start.length); }
static bool is_margin(Margin a, Margin b) { return a.length == b.length && !memcmp(a.at, b.at, a.length); }
static bool has_in(Margin margin, char blank) { return memchr(margin.at, blank, margin.length); }
static const char *indented_with(Margin margin) { return !has_in(margin, '\t') ? "spaces" : has_in(margin, ' ') ? "tabs and spaces" : "tabs"; }
static _Noreturn void fail_indented(const Blocks *blocks, const Line *line, Margin mine, Margin theirs) {
    if (theirs.length && has_in(mine, '\t') != has_in(theirs, '\t'))
        fail(line, "this line is indented with %s, and line %d with %s: indent the lines under one line alike", indented_with(mine), blocks->first[blocks->depth]->number, indented_with(theirs));
    fail(line, "this indentation matches no line above");
}

/* ---- a line in its block */
static void refuse_other_comments(const Line *line) { /* `# ...` and `// ...`, of other languages */
    const char *text = line->text;
    if (text[0] == '#' && strchr(" \t#", text[1]))
        fail(line, "a comment is plain lines with --- under them, or === under what the file is: take the `#` off each line, the `---` line too");
    if (text[0] == '/' && text[1] == '/') fail(line, "a comment is plain lines with --- under them, or === under what the file is, with no `//`");
}
static void line_up(Blocks *blocks, const Line *line, Margin mine) { /* with the first line of its block */
    int depth = blocks->depth;
    const Margin theirs = blocks->first[depth] ? blocks->margin[depth] : (Margin){"", 0};
    Line *header = depth == 1 && blocks->first[1] && !blocks->open[0]->about ? blocks->open[0] : NULL;
    if (header && starts_margin(mine, theirs)) { /* the lines so far are further in: they say something of the word */
        header->about = header->below.length;
        blocks->first[1] = NULL;
    } else if (!is_margin(mine, theirs) && (blocks->first[depth] || !depth)) fail_indented(blocks, line, mine, theirs);
}
static void end_word(Blocks *blocks) {
    Line *word = blocks->only_said;
    if (word && !word->about && word->below.length == blocks->said) word->about = blocks->said;
    blocks->only_said = NULL;
}
static void add_line(Blocks *blocks, Line *line, Margin mine) {
    while (blocks->depth && !starts_margin(blocks->margin[blocks->depth - 1], mine)) blocks->depth--;
    int depth = blocks->depth;
    if (!depth) refuse_other_comments(line);
    if (depth == DEEPEST) fail(line, "indented too deeply");
    line_up(blocks, line, mine);
    if (!depth) end_word(blocks);

    push(depth ? &blocks->open[depth - 1]->below : &blocks->top, line);
    if (!blocks->first[depth]) blocks->first[depth] = line;
    blocks->first[depth + 1] = NULL; /* a block under this line starts afresh */
    blocks->margin[depth] = mine;
    blocks->open[depth] = line;
    blocks->depth = depth + 1;
}
static void add_comment(Blocks *blocks, const Raw *raw) { /* in the place of a body, when it is less indented than what is said of the word */
    bool in_word = blocks->depth && blocks->first[1];
    if (!in_word || !raw->indent || raw->indent >= blocks->margin[1].length) return;
    blocks->only_said = blocks->open[0], blocks->said = blocks->open[0]->below.length;
}

/* ---- a file */
static List read_lines(const char *path, const char *text, size_t length) {
    Blocks blocks = {0};
    const Raws raws = raw_lines(path, text, length);
    for (int n = 0; n < raws.length; n++) {
        const Raw *raw = &raws.at[n];
        if (raw->comment) add_comment(&blocks, raw);
        if (raw->comment || is_empty(raw)) continue;
        Line *line = take(sizeof *line);
        *line = (Line){.file = path, .text = said_by_raw(raw), .number = n + 1, .indent = raw->indent};
        add_line(&blocks, line, (Margin){raw->text, raw->indent});
    }
    end_word(&blocks);
    return blocks.top;
}
List read_file(const char *path) {
    size_t length;
    const char *text = bytes_of(path, &length);
    if (!text) fail(NULL, errno == ENOENT ? "there is no file or folder called %s here" : "cannot read %s: %s", path, strerror(errno));
    return read_lines(path, text, length);
}
List read_text(const char *path, const char *text) { return read_lines(path, text, strlen(text)); }

char *next_line(const char **at) { /* of a text, with what ends it, and *AT past it; NULL after the last */
    const char *line = *at;
    if (!*line) return NULL;
    size_t length = strcspn(line, "\n");
    length += line[length] == '\n';
    *at += length;
    return copy(line, length);
}
void source_remembers(void) { signs_remember(), raw_remembers(), fails_remember(); }
