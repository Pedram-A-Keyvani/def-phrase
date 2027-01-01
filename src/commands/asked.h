/* What is asked of the compiler. */
#ifndef ASKED_H
#define ASKED_H
#include "../load/texts.h"

typedef enum { ASK_RUN, ASK_BUILD, ASK_C, ASK_KINDS, ASK_PROOFS, ASK_WORDS, ASK_PROBLEMS, ASK_NEW, ASK_ADD, ASK_REMOVE, ASK_INSTALL, ASK_LIST } Ask;
typedef struct {
    Ask ask;
    const char *program; /* a file, or the folder of a package: this one when none is said */
    const char *more;    /* the OUTPUT, or the PACKAGE */
    const char *name;    /* `--as NAME`, or NULL */
    const char *library; /* `from ADDRESS`, or NULL */
    bool tabs, json;     /* `--tabs`, `--json` */
} Asked;

bool kernel_has(const char *command);
Asked asked_by(List words);      /* the command and what it is given; what it does not take ends here, with how it is used */
_Noreturn void tell_usage(void);

int do_command(const List *words);          /* commands.c: of char; what the compiler exits with */
int do_language_command(const List *words); /* of_language.c */
const char *file_of(const char *program);   /* the file it starts in */
#endif
