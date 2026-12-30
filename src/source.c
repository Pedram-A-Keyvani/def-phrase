/* Files become lines, indented lines go under the line above them, and a line
 * becomes tokens when someone reads it as def-phrase. */
#include "inside.h"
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
static List rewrites; /* of Rewrite, set by `rewrite` */
typedef struct { const Line *line; const char *text; } Rewrite;
void rewrite(const Line *line, const char *text) {
    Rewrite *made = take(sizeof *made);
    made->line = line, made->text = text;
    push(&rewrites, made);
}
static bool structured, as_json; /* `def-phrase problems`: the error is a record for a tool, not words for a person */
void report_problems(bool on, bool json) { structured = on, as_json = json; }
/* TEXT in quotes, as JSON writes a string */
static void json_text(const char *text) {
    putchar('"');
    for (const unsigned char *s = (const unsigned char *)text; *s; s++) {
        if (*s == '"' || *s == '\\') printf("\\%c", *s);
        else if (*s == '\n') fputs("\\n", stdout);
        else if (*s == '\t') fputs("\\t", stdout);
        else if (*s < 0x20) printf("\\u%04x", *s);
        else putchar(*s);
    }
    putchar('"');
}

/* the text of LINE for a person: as the file has it */
const char *shown_text(const Line *line) { return line->told ? line->told->text : line->text; }
/* a record, tab between its fields: file, line, message, and the resources that would fix it, apart by |.
 * They are what a message that says it cannot read the line without `the resource X` names. */
#define RESOURCE "the resource `"
/* whether a message says which resources would fix it */
static bool asks_use(const char *message) {
    return !strncmp(message, "cannot read this sentence without ", 34) || strstr(message, ", which this file does not use: it needs the resource `") ||
           strstr(message, "and no word this file uses has it"); /* a word of a library */
}
static int letters_of(const char *text, int bytes) { /* the letters in the first BYTES of TEXT */
    int letters = 0;
    for (int i = 0; i < bytes && text[i]; i++) letters += (text[i] & 0xC0) != 0x80;
    return letters;
}
/* where letter COLUMN (from 1) of the text of LINE is in the file: moves it, and gives its line's number. With none, a sentence that
 * is one of several in its line is told by its own letters */
static int in_file(const Line *line, int *column, int *letters) {
    if (!line->pieces.length) return line->number;
    const Piece *piece = line->pieces.at[0], *next = line->pieces.length > 1 ? line->pieces.at[1] : NULL;
    if (!*column) {
        int length = next ? (int)strlen(piece->of) - piece->at : (int)strlen(line->text);
        if (!piece->at && piece->of[length] && !piece->of[length + 1]) return piece->number;
        *column = letters_of(piece->of, piece->at) + 1, *letters = letters_of(piece->of + piece->at, length);
        return piece->number;
    }
    int at = 0;
    for (int seen = 0; line->text[at] && (seen += (line->text[at] & 0xC0) != 0x80) < *column; at++) {}
    for (size_t i = 1; i < line->pieces.length && ((Piece *)line->pieces.at[i])->from <= at; i++) piece = line->pieces.at[i];
    *column = letters_of(piece->of, piece->at + at - piece->from) + 1;
    return piece->number;
}
static void problem(const Line *line, const char *message) {
    Text fixes = {0};
    if (asks_use(message))
        for (const char *s = strstr(message, RESOURCE); s; s = strstr(s, RESOURCE)) {
            s += strlen(RESOURCE);
            const char *end = strchr(s, '`');
            if (!end) break;
            add(&fixes, "%s%.*s", fixes.length ? "|" : "", (int)(end - s), s);
        }
    if (as_json) { /* [{"file", "line", "text", "message", "uses", "column", "letters", "note", "rewrites"}]: the line is 0 when the error is in no line */
        /* a note that starts with a line of carets under the line says where in it: a letter from 1, and how many */
        const char *rest = after;
        int column = 0, letters = 0;
        if (rest && !strncmp(rest, "    ", 4)) {
            const char *s = rest + 4;
            while (*s == ' ') s++;
            while (s[letters] == '^') letters++;
            if (letters && (!s[letters] || s[letters] == '\n')) column = (int)(s - rest) - 3, rest = s[letters] ? s + letters + 1 : NULL;
            else letters = 0;
        }
        int number = line ? in_file(line, &column, &letters) : 0;
        fputs("[{\"file\": ", stdout), json_text(line ? line->file : "");
        printf(", \"line\": %d, \"text\": ", number), json_text(line ? shown_text(line) : "");
        fputs(", \"message\": ", stdout), json_text(message);
        fputs(", \"uses\": [", stdout);
        for (const char *s = fixes.length ? fixes.at : "", *end; *s; s = *end ? end + 1 : end) {
            end = strchr(s, '|');
            if (!end) end = s + strlen(s);
            printf("%s", s > fixes.at ? ", " : ""), json_text(form("%.*s", (int)(end - s), s));
        }
        if (column) printf("], \"column\": %d, \"letters\": %d, \"note\": ", column, letters);
        else fputs("], \"column\": null, \"letters\": null, \"note\": ", stdout);
        if (rest) json_text(rest);
        else fputs("null", stdout);
        fputs(", \"rewrites\": [", stdout); /* lines written another way that fix it: [{"line", "text"}] */
        for (size_t i = 0; i < rewrites.length; i++) {
            const Rewrite *made = rewrites.at[i];
            printf("%s{\"line\": %d, \"text\": ", i ? ", " : "", made->line->number), json_text(made->text), putchar('}');
        }
        fputs("]}]\n", stdout);
        return;
    }
    printf("%s\t%d\t", line ? line->file : "", line ? line->number : 0);
    for (const char *s = message; *s; s++) putchar(*s == '\t' || *s == '\n' ? ' ' : *s);
    printf("\t%s\n", fixes.length ? fixes.at : "");
}

/* NOTE, whose first line has carets under a part of LINE's text, with them under that part of the sentence as it is told */
static const char *carets_told(const Line *line, const char *note) {
    size_t blank = strspn(note, " "), carets = strspn(note + blank, "^"), at = 0, place = 0;
    if (blank < 4 || !carets || (note[blank + carets] && note[blank + carets] != '\n')) return note;
    for (size_t seen = 0; line->text[at] && (seen += (line->text[at] & 0xC0) != 0x80) < blank - 3; at++) {}
    const Piece *piece = NULL, *told = NULL;
    for (size_t i = 0; i < line->pieces.length; i++)
        if (((Piece *)line->pieces.at[i])->from <= (int)at) piece = line->pieces.at[i];
    for (size_t i = 0; piece && i < line->told->pieces.length; i++) {
        const Piece *one = line->told->pieces.at[i];
        if (one->of == piece->of && one->at <= piece->at) told = one;
    }
    if (!told) return note;
    size_t from = told->from + piece->at + at - piece->from - told->at;
    for (size_t i = 0; i < from && line->told->text[i]; i++) place += (line->told->text[i] & 0xC0) != 0x80;
    return form("%*s%s", (int)place + 4, "", note + blank);
}
_Noreturn void fail(const Line *line, const char *format, ...) {
    if (trying()) give_up();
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
    if (line) fprintf(stderr, "\n    %s", shown_text(line));
    if (after) fprintf(stderr, "\n%s", line && line->told ? carets_told(line, after) : after);
    fputc('\n', stderr);
    exit(1);
}

static bool starts_with(const char *text, const char *start) { return !strncmp(text, start, strlen(start)); }

static const char *indented_with(const char *margin) {
    return !strchr(margin, '\t') ? "spaces" : strchr(margin, ' ') ? "tabs and spaces" : "tabs";
}

/* the next line of a text, with what ends it, and *AT past it; NULL after the last */
char *next_line(const char **at) {
    const char *line = *at;
    if (!*line) return NULL;
    size_t length = strcspn(line, "\n");
    *at += length += line[length] == '\n';
    return copy(line, length);
}

static List read_lines(const char *path, const char *text, size_t length);
List read_file(const char *path) {
    size_t length;
    const char *text = bytes_of(path, &length);
    if (!text) fail(NULL, errno == ENOENT ? "there is no file or folder called %s here" : "cannot read %s: %s", path, strerror(errno));
    return read_lines(path, text, length);
}
List read_text(const char *path, const char *text) { return read_lines(path, text, strlen(text)); }
/* A comment is plain lines with a line of three marks or more under them: === under what the file
 * is, --- under any other. Its lines are the ones just above that line, back to an empty line or a
 * line less indented than it. */
static char marks_line(const char *text) {
    size_t count = strspn(text, text[0] == '=' ? "=" : "-");
    return count >= 3 && !text[count] ? text[0] : 0;
}

typedef struct { const char *text; int indent; bool comment; } Raw;
/* the lines of a text, each marked when it is a line of a comment or the marks under one */
bool is_title(const char *text) {
    size_t small = *text >= 'A' && *text <= 'Z' ? strspn(text + 1, "abcdefghijklmnopqrstuvwxyz") : 0;
    return small && !strcmp(text + 1 + small, ":");
}
/* a comment goes up from its `---` to an empty line, or to a title: `Proofs:` over a comment is no part of it */
static Raw *raw_lines(const char *path, const char *text, size_t size, int *count) {
    Raw *raw = NULL;
    int length = 0, room = 0;
    for (const char *buffer = text, *end = text + size, *next; buffer < end; buffer = next) {
        const char *stop = memchr(buffer, '\n', end - buffer);
        int got = (stop ? stop : end) - buffer;
        next = stop ? stop + 1 : end;
        while (got && strchr("\r\n \t", buffer[got - 1])) got--;
        if (memchr(buffer, 0, got)) fail(NULL, "%s, line %d: a zero byte", path, length + 1);
        if (length == room) {
            Raw *more = take((room = room ? 2 * room : 256) * sizeof *raw);
            if (length) memcpy(more, raw, length * sizeof *raw);
            raw = more;
        }
        int indent = 0;
        while (indent < got && (buffer[indent] == ' ' || buffer[indent] == '\t')) indent++;
        raw[length] = (Raw){copy(buffer, got), indent, false};
        char mark = indent < got ? marks_line(raw[length].text + indent) : 0;
        if (mark) {
            Line at = {.file = path, .text = raw[length].text + indent, .number = length + 1, .indent = indent};
            int top = length;
            while (top && raw[top - 1].text[raw[top - 1].indent] && !(raw[top - 1].indent && is_title(raw[top - 1].text + raw[top - 1].indent)) && !raw[top - 1].comment && raw[top - 1].indent >= indent) raw[--top].comment = true;
            if (top && raw[top - 1].text[raw[top - 1].indent] && !raw[top - 1].comment && raw[top - 1].indent < indent)
                while (top < length && raw[top].indent > indent) raw[top++].comment = false; /* right under a header and further in: what is said of the word */
            if (top == length) fail(&at, "--- under nothing: write the comment on the lines over it");
            for (int i = 0; mark == '=' && i < top; i++)
                if (raw[i].text[raw[i].indent] && !raw[i].comment)
                    fail(&at, "=== is under what the file is, at its top: write --- under any other comment");
            raw[length].comment = true;
        }
        length++;
    }
    *count = length;
    return raw;
}

static List read_lines(const char *path, const char *all, size_t length) {
    /* A line is under the line above it when its indentation starts with that line's and goes on:
     * any number of spaces or tabs, or both, as long as the lines of a block are indented alike. */
    List top = {0};
    Line *open[DEEPEST], *first[DEEPEST + 1] = {0}; /* the first line of the block at each depth */
    const char *margin[DEEPEST + 1];                 /* the indentation of the last line at each depth */
    int depth = 0, count;
    Raw *raw = raw_lines(path, all, length, &count);
    Line *only_said = NULL; /* a word whose body is a comment, still to write, under what is said of it */
    size_t said = 0;
    for (int n = 0; n < count; n++) {
        const char *text = raw[n].text;
        int indent = raw[n].indent;
        if (raw[n].comment && indent && depth && first[1] && (size_t)indent < strlen(margin[1])) only_said = open[0], said = open[0]->below.length;
        if (!text[indent] || raw[n].comment) continue;
        Line *line = take(sizeof *line);
        *line = (Line){.file = path, .text = text + indent, .number = n + 1, .indent = indent};
        const char *mine = copy(text, indent);
        while (depth && !(strlen(margin[depth - 1]) < (size_t)indent && starts_with(mine, margin[depth - 1]))) depth--;
        bool hash = line->text[0] == '#' && strchr(" \t#", line->text[1]); /* `# ...`, a comment of another language */
        if (!depth && (!strncmp(line->text, "//", 2) || hash))
            fail(line, hash ? "a comment is plain lines with --- under them, or === under what the file is: take the `#` off each line, the `---` line too"
                            : "a comment is plain lines with --- under them, or === under what the file is, with no `//`");
        if (depth == DEEPEST) fail(line, "indented too deeply");
        const char *theirs = first[depth] ? margin[depth] : "";
        if (depth == 1 && first[1] && !open[0]->about && strlen(mine) < strlen(theirs) && starts_with(theirs, mine))
            open[0]->about = open[0]->below.length, first[1] = NULL; /* the lines so far are further in: they say something of the word */
        else if (strcmp(mine, theirs) && (first[depth] || !depth)) {
            if (*theirs && !strchr(mine, '\t') != !strchr(theirs, '\t'))
                fail(line, "this line is indented with %s, and line %d with %s: indent the lines under one line alike",
                     indented_with(mine), first[depth]->number, indented_with(theirs));
            fail(line, "this indentation matches no line above");
        }
        if (!depth) { if (only_said && !only_said->about && only_said->below.length == said) only_said->about = said; only_said = NULL; }
        List *beside = depth ? &open[depth - 1]->below : &top;
        push(beside, line);
        if (!first[depth]) first[depth] = line;
        first[depth + 1] = NULL; /* a block under this line starts afresh */
        margin[depth] = mine;
        open[depth++] = line;
    }
    if (only_said && !only_said->about && only_said->below.length == said) only_said->about = said;
    return top;
}

/* the lines of the comment just over line NUMBER of the file PATH, without their indentation: what
 * its writer says the line is; none when there is no comment there */
static const char *path_read;
static Raw *raw_read;
static int raw_length;
static List signs; /* of Sign: those of every file, see below */
static List spelled; /* of Spelled: the names with a sign in them */
void source_remembers(void) {
    remember(&signs, sizeof signs), remember(&spelled, sizeof spelled), remember(&after, sizeof after), remember(&rewrites, sizeof rewrites);
    remember(&path_read, sizeof path_read), remember(&raw_read, sizeof raw_read), remember(&raw_length, sizeof raw_length);
}
static Raw *raw_of(const char *path, int *count) {
    if (!path_read || strcmp(path_read, path)) {
        size_t length;
        const char *text = bytes_of(path, &length);
        if (!text) return *count = 0, NULL;
        raw_read = raw_lines(path, text, length, &raw_length), path_read = copy(path, strlen(path));
    }
    *count = raw_length;
    return raw_read;
}
List comment_over(const char *path, int number) {
    int count;
    Raw *raw = raw_of(path, &count);
    List comment = {0};
    int mark = number - 2;
    if (mark < 0 || mark >= count || !raw[mark].comment || !marks_line(raw[mark].text + raw[mark].indent)) return comment;
    int top = mark;
    while (top && raw[top - 1].comment && !marks_line(raw[top - 1].text + raw[top - 1].indent)) top--;
    for (int i = top; i < mark; i++) push(&comment, (void *)(raw[i].text + raw[mark].indent));
    return comment;
}

/* whether a comment is just under line NUMBER of the file PATH, indented under it */
bool comment_under(const char *path, int number) {
    int count;
    Raw *raw = raw_of(path, &count);
    return number > 0 && number < count && raw[number].comment && raw[number].indent > raw[number - 1].indent;
}
bool comment_after(const char *path, int number) {
    int count;
    Raw *raw = raw_of(path, &count);
    return number > 0 && number < count && raw[number].comment;
}

/* ---- signs: what a def writes right beside a place in capitals, like the `²` of `NUMBER²` and the `√` of
 * `√NUMBER`. The lines of a file that sees the word take the sign apart from what it stands beside, as the
 * def does: `x²` is `x` and `²` there, and a name of its own anywhere else. */
void add_sign(const Sign *sign) {
    for (size_t i = 0; i < signs.length; i++) {
        const Sign *had = signs.at[i];
        if (had->home == sign->home && had->before == sign->before && !strcmp(had->text, sign->text) && !strcmp(had->place, sign->place)) return;
    }
    Sign *kept = take(sizeof *kept);
    *kept = *sign;
    push(&signs, kept);
}
static bool seen_by(const Line *line, const Source *home) {
    if (line->sees_all || line->source == home) return true;
    const Source *from[] = {line->source, line->words_of};
    for (int f = 0; f < 2; f++)
        for (size_t i = 0; from[f] && i < from[f]->uses.length; i++)
            if (from[f]->uses.at[i] == home) return true;
    return false;
}
/* the longest sign at the start of the LENGTH letters at S, or at their end; with a NULL line, of any file */
const Sign *sign_beside(const Line *line, const char *s, size_t length, bool before) {
    const Sign *found = NULL;
    for (size_t i = 0; i < signs.length; i++) {
        const Sign *sign = signs.at[i];
        size_t its = strlen(sign->text);
        if (sign->before != before || its > length || strncmp(before ? s : s + length - its, sign->text, its)) continue;
        if ((!found || its > strlen(found->text)) && (!line || seen_by(line, sign->home))) found = sign;
    }
    return found;
}
/* A name a file sets is that name wherever the file says it, whatever signs are in it: `φβ` where `β` is a
 * sign, `x²`, or `√` alone. */
typedef struct { const Source *home; const char *name; const Line *line; } Spelled;
static bool is_spelled(const Line *line, const char *s, size_t length) {
    if (line->taken_apart && strlen(line->taken_apart) == length && !strncmp(line->taken_apart, s, length)) return false;
    for (size_t i = 0; i < spelled.length; i++) {
        const Spelled *one = spelled.at[i];
        if (one->home == line->source && strlen(one->name) == length && !strncmp(one->name, s, length)) return true;
    }
    return false;
}
static Spelled *spelled_in(const Source *home, const char *name) {
    for (size_t i = 0; i < spelled.length; i++) {
        Spelled *one = spelled.at[i];
        if (one->home == home && !strcmp(one->name, name)) return one;
    }
    return NULL;
}
const Line *name_line(const Source *home, const char *name) {
    const Spelled *one = spelled_in(home, name);
    return one ? one->line : NULL;
}
void keep_name(const Source *home, const char *name, const Line *line) {
    if (spelled_in(home, name)) return;
    Spelled *one = take(sizeof *one);
    *one = (Spelled){home, name, line};
    push(&spelled, one);
}
/* whether LINES say the place called NAME by the sign that is it: `ⁿ`, after `ⁿ is N` */
bool said_by_sign(const List *lines, const char *name) {
    for (size_t l = 0; l < lines->length; l++) {
        const Line *line = lines->at[l];
        for (size_t i = 0; i < signs.length; i++) {
            const Sign *sign = signs.at[i];
            if (!strcmp(sign->place, name) && strstr(line->text, sign->text) && seen_by(line, sign->home)) return true;
        }
        if (said_by_sign(&line->below, name)) return true;
    }
    return false;
}
static bool in_word(unsigned char c) { return c == '_' || c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
static bool digit(char c) { return c >= '0' && c <= '9'; }

static size_t word_length(const char *s) {
    const char *at = s;
    while (in_word(*at) || ((*at == '\'' || *at == '-') && in_word(at[1]) && !digit(at[1]))) at++;
    return at - s;
}
/* whether the LENGTH letters at S, a name that is a sign too, are the sign here: right against a value in brackets
 * or a number, `√(x + 1)`, `(x + 1)²` */
static bool against(const char *text, const char *s, size_t length) {
    const Line any = {.sees_all = true};
    const Sign *before = sign_beside(&any, s, length, true), *after = sign_beside(&any, s, length, false);
    return (before && strlen(before->text) == length && s[length] == '(') ||
           (after && strlen(after->text) == length && s > text && (s[-1] == ')' || s[-1] == ']' || digit(s[-1])));
}

Tokens tokens_of(const Line *line, const char *text) {
    Token found[LONGEST];
    Tokens tokens = {found, 0};
    bool opened = false;
    for (const char *s = text; *s;) {
        if (*s == ' ' || *s == '\t') { s++; continue; }
        if (!strncmp(s, "//", 2))
            fail(line, s == text ? "a comment is plain lines with --- under them, or === under what the file is"
                                 : "a comment is not written after a line: write it over the line, with --- under it");
        const char *start = s;
        Kind kind = MARK;
        const Sign *sign = NULL;
        const char *end = NULL; /* of the word and the signs after it */
        Token *last = tokens.length ? &tokens.at[tokens.length - 1] : NULL;
        bool value_before = last && !opened && (last->kind != MARK || !strcmp(last->text, ")") || !strcmp(last->text, "]"));
        if (*s == '"') {
            s = strchr(s + 1, '"');
            if (!s) fail(line, "a text without its closing quote");
            kind = STRING, s++;
        } else if (digit(*s) || (*s == '-' && digit(s[1]) && (!value_before || s[-1] == ' '))) {
            kind = NUMBER, s++;
            while (digit(*s) || (*s == '.' && digit(s[1]))) s++;
        } else if (in_word(*s) && spelled.length && is_spelled(line, s, word_length(s)) && !against(text, s, word_length(s))) {
            kind = WORD, s += word_length(s);
        } else if ((unsigned char)*s >= 0x80 && (sign = sign_beside(line, s, strlen(s), true))) {
            kind = SIGN, s += strlen(sign->text);
        } else if (in_word(*s)) {
            kind = WORD;
            s += word_length(s);
            end = s;
            while (s > start && (unsigned char)s[-1] >= 0x80 && (sign = sign_beside(line, start, s - start, false))) s -= strlen(sign->text);
        } else if (*s == '|') { /* `|-3|`: a sign after it is another word */
            while (*s == '|') s++;
        } else if (strchr("<>=!+-*/%&|^~", *s)) {
            while (*s && strchr("<>=!+-*/%&^~", *s) && strncmp(s, "//", 2)) s++;
        } else s++;
        opened = kind == SIGN; /* a sign before a value: `√-1` */
        if (tokens.length == LONGEST) fail(line, "the line is too long");
        const char *word = kind == STRING ? copy(start + 1, s - start - 2) : copy(start, s - start);
        if (s > start) tokens.at[tokens.length++] = (Token){kind, word, (int)(start - text), (int)(s - start)};
        while (s < end) { /* the signs after the word, from the left */
            const char *to = end;
            for (const Sign *one; (one = sign_beside(line, s, to - s, false)) && to - (ptrdiff_t)strlen(one->text) > s;) to -= strlen(one->text);
            if (tokens.length == LONGEST) fail(line, "the line is too long");
            tokens.at[tokens.length++] = (Token){SIGN, copy(s, to - s), (int)(s - text), (int)(to - s)};
            s = to;
        }
    }
    tokens.at = take((tokens.length + 1) * sizeof(Token)); /* only the room it needs, and one empty after the last */
    if (tokens.length) memcpy(tokens.at, found, tokens.length * sizeof(Token));
    return tokens;
}

/* the resources named in TEXT, `the resource X`, added to USES once each */
static void uses_named(const char *text, List *uses) {
    for (const char *s = strstr(text, RESOURCE); s; s = strstr(s, RESOURCE)) {
        s += strlen(RESOURCE);
        const char *end = strchr(s, '`');
        if (!end) break;
        const char *use = copy(s, end - s);
        bool again = false;
        for (size_t i = 0; i < uses->length; i++) again |= !strcmp(uses->at[i], use);
        if (!again) push(uses, (void *)use);
        s = end;
    }
}

/* What else FILE needs, when a line of it cannot be read without the resources SAID names: the
 * file is read again with them added at its end, by this compiler in another process, until no
 * line asks for another. One build tells them all, not one a build. "" when there are none; it runs
 * only when a build has failed already. */
const char *more_uses(const char *file, int number, const char *said) {
    if (trying()) return ""; /* no one reads it */
    if (getenv("DEF_PHRASE_ONE_USE")) return ""; /* the reading in the other process: it says only its own */
    const char *text = contents(file);
    if (!*text) return "";
    List uses = {0};
    uses_named(said, &uses);
    size_t first = uses.length;
    if (!first) return "";
    const char *slash = strrchr(file, '/');
    const char *trial = form("%s.def", own(slash ? form("%.*s.%s-uses", (int)(slash - file + 1), file, slash + 1) : form(".%s-uses", file)));
    for (int round = 0; round < 16; round++) {
        FILE *out = fopen(trial, "wb");
        if (!out) return "";
        fprintf(out, "%s\n\nresources\n", text);
        for (size_t u = 0; u < uses.length; u++) fprintf(out, "    %s\n", (char *)uses.at[u]);
        fclose(out);
        /* `def-phrase problems` of it, by this same compiler */
        List ask = {0};
        push(&ask, (void *)this_compiler()), push(&ask, "problems"), push(&ask, (void *)trial);
        int status;
        environment("DEF_PHRASE_ONE_USE", "1");
        const char *said_there = said_by(&ask, true, &status);
        environment("DEF_PHRASE_ONE_USE", NULL);
        size_t before = uses.length;
        const char *message = strchr(said_there, '\t');
        int there = message ? atoi(message + 1) : 0; /* the line that failed is wrong for more than a resource */
        if (there == number) break;
        if (message) message = strchr(message + 1, '\t');
        if (message && asks_use(message + 1)) uses_named(message + 1, &uses);
        if (uses.length == before) break;
    }
    remove(trial);
    Text more = {0};
    for (size_t u = first; u < uses.length; u++)
        add(&more, "%sthe resource `%s`", u == first ? "" : u + 1 == uses.length ? " and " : ", ", (char *)uses.at[u]);
    return more.at ? more.at : "";
}
