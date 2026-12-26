/* Files become lines, indented lines go under the line above them, and a line
 * becomes tokens when someone reads it as def-phrase. */
#include "def-phrase.h"
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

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

/* a record, tab between its fields: file, line, message, and the `use` lines that would fix it, apart by |.
 * The fix is what a message that says it cannot read the line without `use X` names. */
/* whether a message says which `use` lines would fix it */
static bool asks_use(const char *message) {
    return !strncmp(message, "cannot read this line without ", 30) || strstr(message, ", which this file does not use: `use ") ||
           strstr(message, "and no word this file uses has it"); /* `say`, a word of lib/console */
}
static void problem(const Line *line, const char *message) {
    Text fixes = {0};
    if (asks_use(message))
        for (const char *s = strchr(message, '`'); s; s = strchr(s, '`')) {
            const char *end = strchr(s + 1, '`');
            if (!end) break;
            if (!strncmp(s + 1, "use ", 4)) add(&fixes, "%s%.*s", fixes.length ? "|" : "", (int)(end - s - 1), s + 1);
            s = end + 1;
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

static List read_stream(const char *path, FILE *file);
List read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (!file) fail(NULL, errno == ENOENT ? "there is no file or folder called %s here" : "cannot open %s: %s", path, strerror(errno));
    return read_stream(path, file);
}
List read_text(const char *path, const char *text) {
    FILE *file = fmemopen((void *)text, strlen(text), "rb");
    if (!file) fail(NULL, "cannot read the lines made for %s", path);
    return read_stream(path, file);
}
/* A comment is plain lines with a line of three marks or more under them: === under what the file
 * is, --- under any other. Its lines are the ones just above that line, back to an empty line or a
 * line less indented than it. */
static char marks_line(const char *text) {
    size_t count = strspn(text, text[0] == '=' ? "=" : "-");
    return count >= 3 && !text[count] ? text[0] : 0;
}

typedef struct { const char *text; int indent; bool comment; } Raw;
/* the lines of a file, each marked when it is a line of a comment or the marks under one */
static Raw *raw_lines(const char *path, FILE *file, int *count) {
    Raw *raw = NULL;
    int length = 0, room = 0;
    char *buffer = NULL;
    size_t size = 0;
    ssize_t got;
    while ((got = getline(&buffer, &size, file)) >= 0) {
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
    if (ferror(file)) fail(NULL, "cannot read %s", path);
    fclose(file);
    free(buffer);
    *count = length;
    return raw;
}

static List read_stream(const char *path, FILE *file) {
    /* A line is under the line above it when its indentation starts with that line's and goes on:
     * any number of spaces or tabs, or both, as long as the lines of a block are indented alike. */
    List top = {0};
    Line *open[DEEPEST], *first[DEEPEST + 1] = {0}; /* the first line of the block at each depth */
    const char *margin[DEEPEST + 1];                 /* the indentation of the last line at each depth */
    int depth = 0, count;
    Raw *raw = raw_lines(path, file, &count);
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
        FILE *file = fopen(path, "rb");
        if (!file) return *count = 0, NULL;
        raw_read = raw_lines(path, file, &raw_length), path_read = copy(path, strlen(path));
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

/* how long the mark of mathematics at S is, a token of its own: `√` `∛` `²` `³` `×` `÷` `≤` `≥` `≠`; else 0 */
static int math_mark(const char *s) {
    static const char *const marks[] = {"√", "∛", "²", "³", "×", "÷", "≤", "≥", "≠"};
    for (size_t i = 0; i < sizeof marks / sizeof *marks; i++)
        if (!strncmp(s, marks[i], strlen(marks[i]))) return (int)strlen(marks[i]);
    return 0;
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
        } else if (in_word(*s)) {
            kind = WORD;
            while (!math_mark(s) && (in_word(*s) || ((*s == '\'' || *s == '-') && in_word(s[1]) && !digit(s[1])))) s++;
        } else if (strchr("<>=!+-*/%&|^~", *s)) {
            while (*s && strchr("<>=!+-*/%&|^~", *s) && strncmp(s, "//", 2)) s++;
        } else s++;
        if (tokens.length == LONGEST) fail(line, "the line is too long");
        const char *word = kind == STRING ? copy(start + 1, s - start - 2) : copy(start, s - start);
        tokens.at[tokens.length++] = (Token){kind, word, (int)(start - text), (int)(s - start)};
    }
    tokens.at = take((tokens.length + 1) * sizeof(Token)); /* only the room it needs, and one empty after the last */
    if (tokens.length) memcpy(tokens.at, found, tokens.length * sizeof(Token));
    return tokens;
}

/* the `use X` lines named in backticks in TEXT, added to USES once each */
static void uses_named(const char *text, List *uses) {
    for (const char *s = strstr(text, "`use "); s; s = strstr(s + 1, "`use ")) {
        const char *end = strchr(s + 1, '`');
        if (!end) break;
        const char *use = copy(s + 1, end - s - 1);
        bool again = false;
        for (size_t i = 0; i < uses->length; i++) again |= !strcmp(uses->at[i], use);
        if (!again) push(uses, (void *)use);
        s = end;
    }
}

/* What else FILE needs, when a line of it cannot be read without the `use` lines SAID names: the
 * file is read again with them added after its own, by this compiler in another process, until no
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
    const char *trial = slash ? form("%.*s.%s-uses-%d.def", (int)(slash - file + 1), file, slash + 1, (int)getpid())
                              : form(".%s-uses-%d.def", file, (int)getpid());
    for (int round = 0; round < 16; round++) {
        /* the file with the `use` lines found, after its last `use` (else after what the file is, over ===) */
        List lines = {0};
        for (const char *s = text; *s;) { /* every line, the empty ones too */
            const char *end = strchr(s, '\n');
            if (!end) end = s + strlen(s);
            push(&lines, copy(s, end - s));
            s = *end ? end + 1 : end;
        }
        size_t at = 0, last = 0;
        bool any = false;
        for (size_t i = 0; i < lines.length; i++)
            if (!strncmp(lines.at[i], "use ", 4)) last = i + 1, any = true;
        if (any) at = last;
        else
            for (size_t i = 0; i < lines.length; i++)
                if (marks_line(lines.at[i]) == '=') at = i + 1;
        FILE *out = fopen(trial, "w");
        if (!out) return "";
        for (size_t i = 0; i < lines.length; i++) {
            if (i == at) for (size_t u = 0; u < uses.length; u++) fprintf(out, "%s\n", (char *)uses.at[u]);
            fprintf(out, "%s\n", (char *)lines.at[i]);
        }
        if (at >= lines.length) for (size_t u = 0; u < uses.length; u++) fprintf(out, "%s\n", (char *)uses.at[u]);
        fclose(out);
        /* `def-phrase problems` of it, by this same compiler */
        int pipes[2];
        if (pipe(pipes)) break;
        fflush(NULL);
        pid_t child = fork();
        if (child < 0) { close(pipes[0]), close(pipes[1]); break; }
        if (!child) {
            dup2(pipes[1], 1), close(pipes[0]), close(pipes[1]);
            if (!freopen("/dev/null", "w", stderr)) _exit(1);
            setenv("DEF_PHRASE_ONE_USE", "1", 1);
            execl("/proc/self/exe", "def-phrase", "problems", trial, (char *)NULL);
            _exit(1);
        }
        close(pipes[1]);
        Text said_there = {0};
        char buffer[4096];
        ssize_t got;
        while ((got = read(pipes[0], buffer, sizeof buffer)) > 0) add(&said_there, "%.*s", (int)got, buffer);
        close(pipes[0]);
        waitpid(child, NULL, 0);
        size_t before = uses.length;
        const char *message = said_there.length ? strchr(said_there.at, '\t') : NULL;
        int there = message ? atoi(message + 1) : 0; /* the line that failed is wrong for more than a `use` */
        if (there == number + (number - 1 >= (int)at ? (int)uses.length : 0)) break;
        if (message) message = strchr(message + 1, '\t');
        if (message && asks_use(message + 1)) uses_named(message + 1, &uses);
        if (uses.length == before) break;
    }
    unlink(trial);
    Text more = {0};
    for (size_t u = first; u < uses.length; u++)
        add(&more, "%s`%s`", u == first ? "" : u + 1 == uses.length ? " and " : ", ", (char *)uses.at[u]);
    return more.at ? more.at : "";
}
