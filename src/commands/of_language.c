/* A command that the kernel does not know is one of the program's language: `def-phrase COMMAND WORDS... PROGRAM`. The program is the
 * last word, when a file or a folder is called so, else the package in this folder. */
#include <stdio.h>
#include "asked.h"

enum { MOST_WORDS = sizeof ((Hook *)0)->args / sizeof *((Hook *)0)->args };
static void give_words(Hook *hook, const List *words, size_t count) {
    for (size_t i = 0; i < count && i < MOST_WORDS; i++) hook->args[i] = words->at[i];
}
static int do_told_or_in_c(Program *program, Hook *hook) {
    each(const Command, command, &program->told_commands) if (same(command->name, hook->args[0])) return run_command(command, program, hook->args);
    hook->declined = true;
    for (size_t i = 0; hook->declined && i < program->commands.length; i++) {
        hook->declined = false; /* it says so itself */
        ((HookFunction)program->commands.at[i])(hook);
    }
    return hook->status;
}
int do_language_command(const List *words) {
    const char *last = words->at[words->length - 1];
    bool given = words->length > 1 && is_there(last);
    const char *app = given ? slashed(last) : ".";
    reading_only = bodies_to_write = true;
    Program *program = load(file_of(app), app);

    Hook hook = {.program = program};
    give_words(&hook, words, words->length - given);
    int status = do_told_or_in_c(program, &hook);
    if (hook.declined)
        fail(NULL, "there is no command `def-phrase %s`: %s", hook.args[0],
             program->language ? form("the language %s, which reads this program, has none, nor has another it uses", program->language) : "this program uses no language that reads its lines");
    return fflush(stdout) != 0 ? 1 : status;
}
