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

/* a record, tab between its fields: file, line, message, and the resources that would fix it, apart by |.
 * They are what a message that says it cannot read the line without `the resource X` names. */
#define RESOURCE "the resource `"
/* whether a message says which resources would fix it */
static bool asks_use(const char *message) {
    return !strncmp(message, "cannot read this line without ", 30) || strstr(message, ", which this file does not use: it needs the resource `") ||
           strstr(message, "and no word this file uses has it"); /* `say`, a word of lib/console */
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
        fputs("[{\"file\": ", stdout), json_text(line ? line->file : "");
        printf(", \"line\": %d, \"text\": ", line ? line->number : 0), json_text(line ? line->text : "");
        fputs(", \"message\": ", stdout), json_text(message);
        fputs(", \"uses\": [", stdout);
        for (const char *s = fixes.length ? fixes.at : "", *end; *s; s = *end ? end + 1 : end) {
            end = strchr(s, '|');
            if (!end) end = s + strlen(s);
            printf("%s", s > fixes.at ? ", " : ""), json_text(form("%.*s", (int)(end - s), s));
        }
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
    if (line) fprintf(stderr, "\n    %s", line->text);
    if (after) fprintf(stderr, "\n%s", after);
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
            Line at = {path, raw[length].text + indent, length + 1, indent, {0}, NULL, false, NULL, NULL};
            int top = length;
            while (top && raw[top - 1].text[raw[top - 1].indent] && !raw[top - 1].comment && raw[top - 1].indent >= indent) raw[--top].comment = true;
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
    for (int n = 0; n < count; n++) {
        const char *text = raw[n].text;
        int indent = raw[n].indent;
        if (!text[indent] || raw[n].comment) continue;
        Line *line = take(sizeof *line);
        *line = (Line){path, text + indent, n + 1, indent, {0}, NULL, false, NULL, NULL};
        const char *mine = copy(text, indent);
        while (depth && !(strlen(margin[depth - 1]) < (size_t)indent && starts_with(mine, margin[depth - 1]))) depth--;
        bool hash = line->text[0] == '#' && strchr(" \t#", line->text[1]); /* `# ...`, a comment of another language */
        if (!depth && (!strncmp(line->text, "//", 2) || hash))
            fail(line, hash ? "a comment is plain lines with --- under them, or === under what the file is: take the `#` off each line, the `---` line too"
                            : "a comment is plain lines with --- under them, or === under what the file is, with no `//`");
        if (depth == DEEPEST) fail(line, "indented too deeply");
        const char *theirs = first[depth] ? margin[depth] : "";
        if (strcmp(mine, theirs) && (first[depth] || !depth)) {
            if (*theirs && !strchr(mine, '\t') != !strchr(theirs, '\t'))
                fail(line, "this line is indented with %s, and line %d with %s: indent the lines under one line alike",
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
    return top;
}

/* the lines of the comment just over line NUMBER of the file PATH, without their indentation: what
 * its writer says the line is; none when there is no comment there */
static const char *path_read;
static Raw *raw_read;
static int raw_length;
void source_remembers(void) {
    remember(&after, sizeof after), remember(&rewrites, sizeof rewrites);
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

/* ---- the signs of mathematics */

/* how long the letter at S is, in bytes, with its number in CODE */
static int letter_at(const char *s, unsigned *code) {
    unsigned char c = (unsigned char)*s;
    int length = c < 0xC0 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    *code = length == 1 ? c : c & (0x3F >> (length - 1));
    for (int i = 1; i < length; i++) {
        if (((unsigned char)s[i] & 0xC0) != 0x80) return 1;
        *code = *code << 6 | ((unsigned char)s[i] & 0x3F);
    }
    return length;
}
/* how long the sign of mathematics at S is, a word of its own: `×`, `÷`, the signs of Unicode's block
 * for mathematics (`√ ∑ ∈ ≤ ≠`), and `⌈ ⌉ ⌊ ⌋`; else 0 */
static int math_mark(const char *s) {
    if ((unsigned char)*s < 0x80) return 0;
    unsigned code;
    int length = letter_at(s, &code);
    return code == 0xD7 || code == 0xF7 || (code >= 0x2200 && code <= 0x22FF) || (code >= 0x2308 && code <= 0x230B) ? length : 0;
}
/* what is written raised, small and above the line, and what it says */
static const struct { const char *up, *says; } RAISED_LETTERS[] = {
    {"⁰", "0"}, {"¹", "1"}, {"²", "2"}, {"³", "3"}, {"⁴", "4"}, {"⁵", "5"}, {"⁶", "6"}, {"⁷", "7"}, {"⁸", "8"}, {"⁹", "9"},
    {"⁺", "+"}, {"⁻", "-"}, {"⁽", "("}, {"⁾", ")"},
    {"ᵃ", "a"}, {"ᵇ", "b"}, {"ᶜ", "c"}, {"ᵈ", "d"}, {"ᵉ", "e"}, {"ᶠ", "f"}, {"ᵍ", "g"}, {"ʰ", "h"}, {"ⁱ", "i"}, {"ʲ", "j"}, {"ᵏ", "k"},
    {"ˡ", "l"}, {"ᵐ", "m"}, {"ⁿ", "n"}, {"ᵒ", "o"}, {"ᵖ", "p"}, {"ʳ", "r"}, {"ˢ", "s"}, {"ᵗ", "t"}, {"ᵘ", "u"}, {"ᵛ", "v"}, {"ʷ", "w"},
    {"ˣ", "x"}, {"ʸ", "y"}, {"ᶻ", "z"},
    {"ᴬ", "A"}, {"ᴮ", "B"}, {"ᴰ", "D"}, {"ᴱ", "E"}, {"ᴳ", "G"}, {"ᴴ", "H"}, {"ᴵ", "I"}, {"ᴶ", "J"}, {"ᴷ", "K"}, {"ᴸ", "L"}, {"ᴹ", "M"},
    {"ᴺ", "N"}, {"ᴼ", "O"}, {"ᴾ", "P"}, {"ᴿ", "R"}, {"ᵀ", "T"}, {"ᵁ", "U"}, {"ⱽ", "V"}, {"ᵂ", "W"},
};
/* which of them is at S, or -1 */
static int raised_at(const char *s) {
    if ((unsigned char)*s < 0x80) return -1;
    for (int i = 0; i < (int)(sizeof RAISED_LETTERS / sizeof *RAISED_LETTERS); i++)
        if (!strncmp(s, RAISED_LETTERS[i].up, strlen(RAISED_LETTERS[i].up))) return i;
    return -1;
}
/* what TEXT, written raised, says: `¹⁰` is `10`, `⁻¹` is `-1`, `ⁿ⁺¹` is `n + 1` */
const char *unraised(const char *text) {
    Text out = {0};
    for (int at; *text; text += strlen(RAISED_LETTERS[at].up)) {
        at = raised_at(text);
        if (at < 0) return NULL;
        const char *says = RAISED_LETTERS[at].says;
        bool between = strchr("+-", *says) && out.length && out.at[out.length - 1] != '(';
        add(&out, between ? " %s " : "%s", says);
    }
    return out.at;
}
/* TEXT written raised, or NULL when some letter of it has no raised form */
const char *raised(const char *text) {
    Text out = {0};
    for (; *text; text++) {
        size_t i = 0, count = sizeof RAISED_LETTERS / sizeof *RAISED_LETTERS;
        while (i < count && *RAISED_LETTERS[i].says != *text) i++;
        if (i == count) return NULL;
        add(&out, "%s", RAISED_LETTERS[i].up);
    }
    return out.at;
}
static bool in_word(unsigned char c) { return c == '_' || c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
static bool digit(char c) { return c >= '0' && c <= '9'; }

Tokens tokens_of(const Line *line, const char *text) {
    Token found[LONGEST];
    Tokens tokens = {found, 0};
    for (const char *s = text; *s;) {
        if (*s == ' ' || *s == '\t') { s++; continue; }
        if (!strncmp(s, "//", 2))
            fail(line, s == text ? "a comment is plain lines with --- under them, or === under what the file is"
                                 : "a comment is not written after a line: write it over the line, with --- under it");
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
        } else if (math_mark(s)) {
            s += math_mark(s);
        } else if (raised_at(s) >= 0) {
            kind = RAISED;
            for (int at; (at = raised_at(s)) >= 0;) s += strlen(RAISED_LETTERS[at].up);
        } else if (in_word(*s)) {
            kind = WORD;
            while (!math_mark(s) && raised_at(s) < 0 && (in_word(*s) || ((*s == '\'' || *s == '-') && in_word(s[1]) && !digit(s[1])))) s++;
        } else if (*s == '|') { /* `|-3|`: a sign after it is another word */
            while (*s == '|') s++;
        } else if (strchr("<>=!+-*/%&|^~", *s)) {
            while (*s && strchr("<>=!+-*/%&^~", *s) && strncmp(s, "//", 2)) s++;
        } else s++;
        if (tokens.length == LONGEST) fail(line, "the line is too long");
        const char *word = kind == STRING ? copy(start + 1, s - start - 2) : copy(start, s - start);
        tokens.at[tokens.length++] = (Token){kind, word, (int)(start - text), (int)(s - start)};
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
