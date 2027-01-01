/* def-phrase: what is asked of it is done, by the compiler that has the C of the libraries' hooks.
 *
 *     what each command does                    commands/commands.c
 *     a program is read                         load/load.c, source/source.c
 *     what each value can be is worked out      kinds/kinds.c
 *     and what always holds of it               proofs/proofs.c, follows/follows.c
 *     it is written as C                        write/write.c
 *     and the C is made an app                  making/making.c */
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
