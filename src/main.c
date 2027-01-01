/* def-phrase starts here.
 *
 *     what is asked: `def-phrase COMMAND ...`      commands/asked.c
 *     what each command does                       commands/commands.c
 *
 * To run a program, or to build one, goes through these in order:
 *
 *     its files are read, as lines and tokens      source/source.c
 *     and as words and sentences                   load/load.c
 *     what each value can be is worked out         kinds/kinds.c
 *     and what always holds of it                  proofs/proofs.c, follows/follows.c
 *     it is written as C                           write/write.c
 *     and the C is made an app                     making/making.c
 *
 * Beside that way:
 *
 *     what libraries have the compiler do          hooks/hooks.c
 *     packages, for `new`, `add` and `install`     packages/packages.c
 *     files, memory and the system                 system/system.c
 *
 * The file with the name of its folder says what the others there do. */
#include "commands/asked.h"
#include "making/compiler.h"

int main(int count, char **arguments) {
    system_ready();
    with_its_c_compiler(arguments[0]);
    done_by_latest(&count, &arguments); /* another compiler goes on from here, when there is one with more hooks */
    List words = {0};
    for (int i = 1; i < count; i++) push(&words, arguments[i]);
    return do_command(&words);
}
