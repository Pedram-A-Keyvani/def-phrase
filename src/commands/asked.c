/* What is asked: `def-phrase COMMAND`, and what the command is given. */
#include <stdio.h>
#include <stdlib.h>
#include "asked.h"

/* ---- the commands of the kernel */
typedef enum { NEEDED, MAY_BE_LEFT_OUT } Its_program; /* left out, it is the package in this folder */
typedef struct { const char *name; Ask ask; size_t takes; Its_program program; const char *usage; } Known_command;
static const Known_command known[] = {
    {"run", ASK_RUN, 1, MAY_BE_LEFT_OUT, "run [PROGRAM]"},
    {"build", ASK_BUILD, 2, NEEDED, "build PROGRAM OUTPUT"},
    {"c", ASK_C, 1, MAY_BE_LEFT_OUT, "c [PROGRAM]"},
    {"kinds", ASK_KINDS, 1, MAY_BE_LEFT_OUT, "kinds [PROGRAM]"},
    {"proofs", ASK_PROOFS, 1, MAY_BE_LEFT_OUT, "proofs [PROGRAM]"},
    {"words", ASK_WORDS, 1, MAY_BE_LEFT_OUT, "words [--tabs] [PROGRAM]"},
    {"problems", ASK_PROBLEMS, 1, MAY_BE_LEFT_OUT, "problems [--json] [PROGRAM]"},
    {"new", ASK_NEW, 1, NEEDED, "new FOLDER from ADDRESS"},
    {"add", ASK_ADD, 2, NEEDED, "add PROGRAM PACKAGE[@VERSION] [--as NAME]"},
    {"remove", ASK_REMOVE, 2, NEEDED, "remove PROGRAM PACKAGE"},
    {"install", ASK_INSTALL, 1, MAY_BE_LEFT_OUT, "install [PROGRAM]"},
    {"list", ASK_LIST, 1, MAY_BE_LEFT_OUT, "list [PROGRAM]"},
};
enum { KNOWN = sizeof known / sizeof *known };

static const Known_command *command_called(const char *name) {
    for (size_t i = 0; i < KNOWN; i++) if (same(known[i].name, name)) return &known[i];
    return NULL;
}
bool kernel_has(const char *command) { return command_called(command); }
void tell_usage(void) {
    for (size_t i = 0; i < KNOWN; i++) fprintf(stderr, "%s def-phrase %s\n", i ? "      " : "usage:", known[i].usage);
    fputs("       def-phrase help [PROGRAM]      the commands of the language the program is written in\n"
          "       def-phrase COMMAND [PROGRAM]   one of them\n"
          "       def-phrase --version\n", stderr);
    exit(2);
}

/* ---- what one is given: its options are taken out first, wherever they are */
static const char *taken_out(List *words, size_t at) {
    const char *word = words->at[at];
    memmove(&words->at[at], &words->at[at + 1], (words->length - at - 1) * sizeof *words->at);
    words->length--;
    return word;
}
static bool has_option(List *words, const char *option) {
    for (size_t i = 1; i < words->length; i++) if (same(words->at[i], option)) return taken_out(words, i);
    return false;
}
static const char *option_given(List *words, const char *option) { /* the word after it */
    for (size_t i = 1; i + 1 < words->length; i++) if (same(words->at[i], option)) return taken_out(words, i), taken_out(words, i);
    return NULL;
}
Asked asked_by(List words) {
    const Known_command *command = command_called(words.at[0]);
    Asked asked = {.ask = command->ask, .program = "."};
    if (asked.ask == ASK_WORDS) asked.tabs = has_option(&words, "--tabs");
    if (asked.ask == ASK_PROBLEMS) asked.json = has_option(&words, "--json");
    if (asked.ask == ASK_NEW) asked.library = option_given(&words, "from");
    if (asked.ask == ASK_ADD) asked.name = option_given(&words, "--as");

    size_t given = words.length - 1;
    bool left_out = !given && command->program == MAY_BE_LEFT_OUT;
    if (given != command->takes && !left_out) tell_usage();
    if (given) asked.program = slashed(words.at[1]);
    if (given > 1) asked.more = words.at[2];
    return asked;
}
