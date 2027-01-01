/* An error as a tool reads it: `def-phrase problems`, and `def-phrase problems --json`. */
#include <stdio.h>
#include "record.h"
#include "lacking.h"
#include "pieces.h"

/* ---- with a tab between its fields */
void print_record(const Problem *problem) {
    const Line *line = problem->line;
    printf("%s\t%d\t", line ? line->file : "", line ? line->number : 0);
    for (const char *s = problem->message; *s; s++) putchar(*s == '\t' || *s == '\n' ? ' ' : *s);
    putchar('\t');
    const List fixes = resources_named(problem->message);
    each(const char, fix, &fixes) printf("%s%s", fix == fixes.at[0] ? "" : "|", fix);
    putchar('\n');
}

/* ---- as JSON */
static void print_letter(unsigned char c) {
    if (c == '"' || c == '\\') printf("\\%c", c);
    else if (c == '\n') fputs("\\n", stdout);
    else if (c == '\t') fputs("\\t", stdout);
    else if (c < 0x20) printf("\\u%04x", c);
    else putchar(c);
}
static void print_text(const char *text) {
    putchar('"');
    for (; *text; text++) print_letter(*text);
    putchar('"');
}
static void print_field(const char *name, const char *text) { /* after another; null for no text */
    printf(", \"%s\": ", name);
    if (text) print_text(text);
    else fputs("null", stdout);
}
static void print_letters(const Spot *spot) { /* where in the line */
    if (spot->column) printf(", \"column\": %d, \"letters\": %d", spot->column, spot->letters);
    else fputs(", \"column\": null, \"letters\": null", stdout);
}
static void print_fixes(const List *fixes) {
    fputs(", \"uses\": [", stdout);
    each(const char, fix, fixes) {
        if (fix != fixes->at[0]) fputs(", ", stdout);
        print_text(fix);
    }
    putchar(']');
}
static void print_rewrites(const List *rewrites) {
    fputs(", \"rewrites\": [", stdout);
    each(const Rewrite, made, rewrites) {
        printf("%s{\"line\": %d, \"text\": ", made == rewrites->at[0] ? "" : ", ", made->line->number);
        print_text(made->text);
        putchar('}');
    }
    putchar(']');
}
/* [{"file", "line", "text", "message", "uses", "column", "letters", "note", "rewrites"}]: the line is 0 when the error is in no line */
void print_json(const Problem *problem) {
    const Line *line = problem->line;
    const Carets carets = carets_of(problem->note);
    const Spot spot = line ? spot_in_file(line, &carets) : (Spot){0, carets.column, carets.letters};
    const List fixes = resources_named(problem->message);
    fputs("[{\"file\": ", stdout), print_text(line ? line->file : "");
    printf(", \"line\": %d", spot.number);
    print_field("text", line ? shown_text(line) : "");
    print_field("message", problem->message);
    print_fixes(&fixes);
    print_letters(&spot);
    print_field("note", carets.rest);
    print_rewrites(problem->rewrites);
    fputs("}]\n", stdout);
}
