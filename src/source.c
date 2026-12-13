/* Files become lines, indented lines go under the line above them, and a line
 * becomes tokens when someone reads it as def-lang. */
#include "deflang.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEEPEST 40
#define LONGEST 200 /* tokens in a line */

static const char *after; /* set by `note` */
void note(const char *text) { after = text; }
const char *noted(void) { return after; }
static bool structured; /* `deflang problems`: the error is a record for a tool, not words for a person */
void report_problems(bool on) { structured = on; }

/* a record, tab between its fields: file, line, message, and the `use` lines that would fix it, apart by |.
 * The fix is what a message that says it cannot read the line without `use X` names. */
static void problem(const Line *line, const char *message) {
    Text fixes = {0};
    if (!strncmp(message, "cannot read this line without ", 30))
        for (const char *s = strchr(message, '`'); s; s = strchr(s, '`')) {
            const char *end = strchr(s + 1, '`');
            if (!end) break;
            if (!strncmp(s + 1, "use ", 4)) add(&fixes, "%s%.*s", fixes.length ? "|" : "", (int)(end - s - 1), s + 1);
            s = end + 1;
        }
    printf("%s\t%d\t", line ? line->file : "", line ? line->number : 0);
    for (const char *s = message; *s; s++) putchar(*s == '\t' || *s == '\n' ? ' ' : *s);
    printf("\t%s\n", fixes.length ? fixes.at : "");
}

_Noreturn void fail(const Line *line, const char *format, ...) {
    va_list rest; va_start(rest, format);
    if (structured) {
        char message[2000];
        vsnprintf(message, sizeof message, format, rest);
        problem(line, message);
        fflush(stdout);
        exit(1);
    }
    if (line) fprintf(stderr, "%s, line %d: ", line->file, line->number);
    vfprintf(stderr, format, rest); va_end(rest);
    if (line) fprintf(stderr, "\n    %s", line->text);
    if (after) fprintf(stderr, "\n%s", after);
    fputc('\n', stderr);
    exit(1);
}

static bool starts_with(const char *text, const char *start) { return !strncmp(text, start, strlen(start)); }

static const char *indented_with(const char *margin) {
    return !strchr(margin, '\t') ? "spaces" : strchr(margin, ' ') ? "tabs and spaces" : "tabs";
}

List read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) fail(NULL, errno == ENOENT ? "there is no file or folder called %s here" : "cannot open %s: %s", path, strerror(errno));
    /* A line is under the line above it when its indentation starts with that line's and goes on:
     * any number of spaces or tabs, or both, as long as the lines of a block are indented alike. */
    List top = {0};
    Line *open[DEEPEST], *first[DEEPEST + 1] = {0}; /* the first line of the block at each depth */
    const char *margin[DEEPEST + 1];                 /* the indentation of the last line at each depth */
    int depth = 0, number = 0;
    char *buffer = NULL;
    size_t room = 0;
    ssize_t got;
    while ((got = getline(&buffer, &room, file)) >= 0) {
        number++;
        while (got && strchr("\r\n \t", buffer[got - 1])) got--;
        if (memchr(buffer, 0, got)) fail(NULL, "%s, line %d: a zero byte", path, number);
        int indent = 0;
        while (indent < got && (buffer[indent] == ' ' || buffer[indent] == '\t')) indent++;
        if (indent == got || !strncmp(buffer + indent, "//", 2)) continue;
        Line *line = take(sizeof *line);
        *line = (Line){path, copy(buffer + indent, got - indent), number, indent, {0}, NULL, false, NULL};
        const char *mine = copy(buffer, indent);
        while (depth && !(strlen(margin[depth - 1]) < (size_t)indent && starts_with(mine, margin[depth - 1]))) depth--;
        if (depth == DEEPEST) fail(line, "indented too deeply");
        const char *theirs = first[depth] ? margin[depth] : "";
        if (strcmp(mine, theirs) && (first[depth] || !depth)) {
            if (*theirs && !strchr(mine, '\t') != !strchr(theirs, '\t'))
                fail(line, "this line is indented with %s, and line %d with %s: indent the lines of a block alike",
                     indented_with(mine), first[depth]->number, indented_with(theirs));
            fail(line, "this indentation matches no line above");
        }
        List *beside = depth ? &open[depth - 1]->below : &top;
        push(beside, line);
        if (!first[depth]) first[depth] = line;
        first[depth + 1] = NULL; /* a block under this line starts afresh */
        margin[depth] = mine;
        open[depth++] = line;
    }
    if (ferror(file)) fail(NULL, "cannot read %s", path);
    fclose(file);
    free(buffer);
    return top;
}

static bool in_word(unsigned char c) { return c == '_' || c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
static bool digit(char c) { return c >= '0' && c <= '9'; }

Tokens tokens_of(const Line *line, const char *text) {
    Tokens tokens = {take(LONGEST * sizeof(Token)), 0};
    for (const char *s = text; *s;) {
        if (*s == ' ' || *s == '\t') { s++; continue; }
        if (!strncmp(s, "//", 2)) break;
        const char *start = s;
        Kind kind = MARK;
        Token *last = tokens.length ? &tokens.at[tokens.length - 1] : NULL;
        bool value_before = last && (last->kind != MARK || !strcmp(last->text, ")") || !strcmp(last->text, "]"));
        if (*s == '"') {
            s = strchr(s + 1, '"');
            if (!s) fail(line, "a text without its closing quote");
            kind = STRING, s++;
        } else if (digit(*s) || (*s == '-' && digit(s[1]) && (!value_before || s[-1] == ' '))) {
            kind = NUMBER, s++;
            while (digit(*s) || (*s == '.' && digit(s[1]))) s++;
        } else if (in_word(*s)) {
            kind = WORD;
            while (in_word(*s) || ((*s == '\'' || *s == '-') && in_word(s[1]) && !digit(s[1]))) s++;
        } else if (strchr("<>=!+-*/%&|^~", *s)) {
            while (*s && strchr("<>=!+-*/%&|^~", *s) && strncmp(s, "//", 2)) s++;
        } else s++;
        if (tokens.length == LONGEST) fail(line, "the line is too long");
        const char *word = kind == STRING ? copy(start + 1, s - start - 2) : copy(start, s - start);
        tokens.at[tokens.length++] = (Token){kind, word, (int)(start - text), (int)(s - start)};
    }
    return tokens;
}
