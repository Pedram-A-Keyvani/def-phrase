/* What is wrong is told once, and ends it all: to a person, the line and what helps to fix it; or to a tool, as a record. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "fails.h"
#include "pieces.h"
#include "record.h"

/* ---- what is told after it */
static const char *after;
static List rewrites; /* of Rewrite */
void note(const char *text) { after = text; }
const char *noted(void) { return after; }
void rewrite(const Line *line, const char *text) {
    Rewrite *made = take(sizeof *made);
    *made = (Rewrite){line, text};
    push(&rewrites, made);
}
void fails_remember(void) { remember(&after, sizeof after), remember(&rewrites, sizeof rewrites); }

/* ---- to whom */
static Told_to reader = A_PERSON;
void tell_problems_to(Told_to who) { reader = who; }
const char *shown_text(const Line *line) { return line->told ? line->told->text : line->text; } /* as the file has it */

static void tell_tool(const Line *line, const char *format, va_list rest) {
    char message[2000];
    vsnprintf(message, sizeof message, format, rest);
    const Problem problem = {line, message, after, &rewrites};
    if (reader == A_TOOL_OF_JSON) print_json(&problem);
    else print_record(&problem);
    fflush(stdout);
}
static void tell_person(const Line *line, const char *format, va_list rest) {
    if (line) fprintf(stderr, "%s, line %d: ", line->file, line->number);
    vfprintf(stderr, format, rest);
    if (line) fprintf(stderr, "\n    %s", shown_text(line));
    if (after) fprintf(stderr, "\n%s", line && line->told ? carets_told(line, after) : after);
    fputc('\n', stderr);
}
_Noreturn void fail(const Line *line, const char *format, ...) {
    if (trying()) give_up();
    va_list rest;
    va_start(rest, format);
    if (reader == A_PERSON) tell_person(line, format, rest);
    else tell_tool(line, format, rest);
    va_end(rest);
    exit(1);
}
