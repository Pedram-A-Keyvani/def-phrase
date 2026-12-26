/* What the compiler asks of the system, in one place, and with standard C where it can be. */
#include "def-phrase.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* an argument as a command line has it: in quotes, so that a space in it does not end it */
static void add_quoted(Text *out, const char *argument) {
    add(out, "%s\"", out->length ? " " : "");
    for (const char *c = argument; *c; c++) add(out, strchr("\"\\$`", *c) ? "\\%c" : "%c", *c);
    add(out, "\"");
}
/* Runs a program and waits for it; gives what it exits with, 0 when all went well. What it says of
 * errors goes to the file ERRORS, when there is one. `system` gives the exit code itself, or that
 * times 256, by the system. */
int start(const List *arguments, const char *errors) {
    Text command = {0};
    for (size_t i = 0; i < arguments->length; i++) add_quoted(&command, arguments->at[i]);
    if (errors) add(&command, " 2>"), add_quoted(&command, errors);
    fflush(NULL);
    int status = system(command.at);
    return status > 255 ? status / 256 : status;
}
/* The program does the rest in the place of this one, so that stopping this one stops it. Where that
 * cannot be, it is started and waited for. */
_Noreturn void become(const List *arguments) {
    List all = {0};
    for (size_t i = 0; i < arguments->length; i++) push(&all, arguments->at[i]);
    push(&all, NULL);
    fflush(NULL);
    execv(all.at[0], (char **)all.at);
    exit(start(arguments, NULL));
}
