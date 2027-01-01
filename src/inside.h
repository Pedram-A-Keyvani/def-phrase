/* What the compiler's files have of each other and the C of hooks does not see: a name here is never one
 * a library's C cannot have. */
#ifndef INSIDE_H
#define INSIDE_H
#include "def-phrase.h"
#ifndef DEF_PHRASE_VERSION
#define DEF_PHRASE_VERSION "unknown" /* built without make */
#endif

/* follows/: what follows from what is known */
typedef struct { const Node *node; bool truth; const Node *when; /* it is so when this is, or NULL */ } Known;
const Node *one_line(const Word *word);
bool gives_the_same(const Node *node), changes_nothing(const Node *node), steady(const Word *word);
const Node *filled_in(const Node *node, const Node *const *places, int takes);
bool calls(const Node *node, const Word *word);
const Node *call_of(Word *word);
Known plain_known(const Node *node, bool truth);
void know(List *facts, Known fact);
int rule_place(const Word *word);
const Node *said_by_line(Program *program, Word *asked, const Node **when);
const Node *with_result(const Word *asked, const Node *node, const Node *result);
bool shown(Program *of, Word *word, Known goal, const List *facts);
/* proofs/: how far a def is with what it proves */
typedef struct Proving {
    enum { NOT_SEEN, BEING_PROVEN, PROVEN, NOT_PROVEN } state;
    bool of_itself;     /* a line of it speaks of a call of itself */
    List uses, unshown; /* the words whose lines it uses; what it uses needs, and nothing shows */
    Word *waits;        /* not shown while this one was being proven: asked again when it is done */
} Proving;
Proving *now_proving(void);
bool usable(Word *word);
const List *promises(Word *word), *needs_asked(Word *word); /* of Word: a question for each line under `Proofs:`, and each need */
Word *promise_read(Program *program, Word *asked);
void prove_all(const Types *types);
char *report_proofs(Program *program, size_t *left);

/* how the first line of an app's C starts, when its libraries need some of C's: then their names, `sqlite3 z`, and the end of the comment */
#define LINKS_WITH "/* links with: "

/* kinds/versions.c */
void kinds_known(Word *word); /* what each version of a word in C takes, once they are read */

/* write/cuts.c: the C of machines, as the compiler fills it in */
void cut_apart(Word *word);
bool has_name(const char *code, const char *name); /* NAME is in CODE, as a whole word */
void as_written(Text *out, const List *lines);     /* lines of C, as they are in the file */

/* commands/told_command.c: a command told in def-phrase */
typedef struct { const char *name, *file; Line *line; /* what it does is under it */ List takes; /* of char: `--json`, `LINE` */ } Command;
const char *temporary_folder(void); /* making/making.c: for what is built and run once */
int run_command(const Command *command, Program *program, const char *const *given);
void use_other_packages(const char *folder); /* packages/built.c */
/* load/ */
Program *load_command(const Command *command); /* its lines as an app, that sees what its file sees */
void wrap_first(List *out, const Line *where, const Source *home), wrap_last(List *out, const Line *where, const Source *home); /* the lines that start, and end, what runs while compiling */
const char *escaped(const char *text);         /* as a record has it */
const char *lines_text(const List *lines);     /* as written, indented as they are under the first */

/* system/memory.c */
/* What WORK gives, with nothing of what it did left, as `tried`, but an error there is an error: said, and the end of it all. */
const char *apart(const char *(*work)(void *), void *given);
void source_remembers(void), kinds_remember(void), packages_remember(void), hooks_remember(void);
/* hooks/hooks.c: the C of hooks, in the compiler itself */
const char *hooks_of(const char *source, const char *folder, const char *numbers);
HookFunction hook_function(const char *hooks, int number);
typedef struct { const char *hash; int number; HookFunction function; } BuiltIn;
extern const char *const built_home; /* the kernel's folder, for a compiler that is not in it */
void done_by_latest(int *count, char ***arguments);
const char *this_compiler(void); /* what starts it */
/* source/ */
typedef enum { A_PERSON, A_TOOL, A_TOOL_OF_JSON } Told_to;
void tell_problems_to(Told_to who); /* `def-phrase problems`: what is wrong, as a record */
char *next_line(const char **at);
/* system/home.c: the files the compiler carries inside it */
typedef struct { const char *name; const unsigned char *at; size_t length; } Packed;
extern const Packed packed[]; /* make writes it, with system/pack.c */
const char *home_name(void);
/* system/system.c: all that is asked of the system */
void system_ready(void);
const char *slashed(const char *path);
bool from_the_top(const char *path);
const char *real_path(const char *path);
const char *home_folder(void);
const char *folder_for_a_while(void);
bool is_there(const char *path);
bool is_folder(const char *path);
const char *part_in(const char *folder, const char *name); /* packages/uses.c: the folder NAME there, when it is a part of it */
bool is_chapter(const char *folder);
char *bytes_of(const char *path, size_t *length);
List names_in(const char *folder);
bool moved(const char *from, const char *to);
bool kept_as(const char *mine, const char *path);
bool used_now(const char *path);
const char *network_library(void); /* what an app is linked with for the network, or NULL when the C library has it */
const char *program_file(const char *name);
const char *found_program(const char *name);
void first_in_path(const char *folder);
const char *own(const char *path);
void write_whole(const char *path, const void *from, size_t length);
void write_once(const char *path, const void *from, size_t length);
long long age_of(const char *path);
void make_folders(const char *path);
const char *new_folder(const char *start);
void remove_folder(const char *path);
int start(const List *arguments, const char *said, const char *errors);
const char *said_by(const List *arguments, bool quiet, int *status);
void environment(const char *name, const char *value);
_Noreturn void become(const List *arguments);
#endif
