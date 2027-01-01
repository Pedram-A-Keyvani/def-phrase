/* The program as a command told in def-phrase is given it, in records:
 *
 *     asked      what the command was given: LINE is "12", `--json` is yes or no
 *     start      the file the package starts in; empty for a file that is read by itself
 *     files      each file of the program: its path, its name, its words, its lines, and what they say
 *     glossary   each word that is said in all that, by its number, once */
#include <stdlib.h>
#include "told_program.h"
#include "sentences.h"
#include "vocabulary.h"
#include "../load/records.h"

/* ---- what the command is asked: `describe --json LINE` may have `--json`, and has one word more */
static bool is_option(const char *word) { return !strncmp(word, "--", 2); }
static _Noreturn void fail_usage(const Command *command) {
    Text takes = {0};
    add(&takes, "%s", "");
    each(const char, word, &command->takes) add(&takes, is_option(word) ? " [%s]" : " %s", word);
    fail(NULL, "write `def-phrase %s%s [PROGRAM]`", command->name, takes.at);
}
static void tell_asked(Text *out, const Command *command, const char *const *given) {
    add_table(out, 0, "asked");
    const char *const *next = given + 1;
    each(const char, word, &command->takes) {
        bool option = is_option(word), is_next = *next && (option ? same(word, *next) : !is_option(*next));
        if (option) add_truth(out, 1, word, is_next);
        else if (is_next) add_text(out, 1, word, *next);
        else fail_usage(command);
        next += is_next;
    }
    if (*next && !command->takes.length) fail(NULL, "there is no file or folder called %s here", *next);
    if (*next) fail_usage(command);
}
/* A command that takes a LINE is asked about the word there, and no other is read: it takes no longer in a large program. */
typedef enum { NO_LINE = -1, WHOLE_PROGRAM = 0 } Where;
static long line_asked(const Command *command, const char *const *given) {
    const char *const *next = given + 1;
    each(const char, word, &command->takes) {
        if (same(word, "LINE")) {
            long line = strtol(*next, NULL, 10);
            return line > 0 ? line : NO_LINE;
        }
        next += !is_option(word) || same(word, *next);
    }
    return WHOLE_PROGRAM;
}

/* ---- its files */
typedef struct {
    Program *program;
    Text out;
    int *said;         /* by a word's number: 1 for one that is said in what is told */
    int *uses;         /* and how often it is used; NULL when not all is read */
    const char **more; /* and what more there is of one that the program defines */
} Telling;

static bool starts_on(const Word *word, long line) {
    each(const Line, header, &word->headers) if (header->number == line) return true;
    return false;
}
static void tell_defined(Telling *telling, Word *word) {
    const int number = word->number;
    Text more = {0};
    tell_own_word(&more, 2, word, telling->uses ? telling->uses[number] + word->used_while_compiling : USES_NOT_COUNTED, telling->said);
    telling->said[number] = 1, telling->more[number] = more.at;
    add_item(&telling->out, 3, form("%d", number));
}
static void tell_word_on(Telling *telling, const Source *file, long line) {
    add_list(&telling->out, 2, "vocabulary");
    each(Word, word, &telling->program->words) {
        if (!word->line || word->line->source != file || !starts_on(word, line)) continue;
        read_alone(telling->program, word);
        tell_defined(telling, word);
        return;
    }
}
static void tell_words_of(Telling *telling, const Source *file) {
    add_list(&telling->out, 2, "vocabulary");
    each(Word, word, &telling->program->words) if (word->line && word->line->source == file) tell_defined(telling, word);
}
static void tell_story(Telling *telling, const Source *file, const Body *main) { /* its lines that are of no word */
    List lines = {0}, statements = {0};
    each(Line, line, &telling->program->main) if (line->source == file) push(&lines, line);
    each(Statement, statement, &main->lines) if (statement->line->source == file) push(&statements, statement);
    tell_block(&telling->out, 2, &lines);
    tell_sentences(&telling->out, 2, "sentences", &statements, telling->said);
}
static const char *name_said(const Program *program, const Source *file) { /* as errors name it */
    each(const Word, word, &program->words) if (word->line && word->line->source == file) return word->line->file;
    each(const Line, line, &program->main) if (line->source == file) return line->file;
    return file->path;
}
static void name_file(Telling *telling, const Source *file) {
    add_table(&telling->out, 1, "");
    add_text(&telling->out, 2, "path", file->path);
    add_text(&telling->out, 2, "name", name_said(telling->program, file));
}
static List own_files(Source *top) { /* those of its own package that the program reaches, the one it starts in first */
    List files = {0};
    push(&files, top);
    for (size_t i = 0; i < files.length; i++) { /* the list grows */
        const Source *file = files.at[i];
        each(Source, used, &file->uses) if (!in_library(used) && !has_item(&files, used)) push(&files, used);
    }
    return files;
}
static void tell_all(Telling *telling, int *uses) {
    Program *program = telling->program;
    const Body *main = read_all(program);
    count_uses(program, main, uses);
    telling->uses = uses;
    const List files = own_files(program->top);
    each(const Source, file, &files) {
        name_file(telling, file);
        tell_words_of(telling, file);
        tell_story(telling, file, main);
    }
}

/* ---- all of it */
static void tell_start(Text *out, const char *top) {
    const char *start = start_of(app_folder(top));
    add_text(out, 0, "start", start && same(start, last_name(top)) ? top : "");
}
static void tell_glossary(Telling *telling) {
    add_table(&telling->out, 0, "glossary");
    each(const Word, word, &telling->program->words) {
        if (!telling->said[word->number]) continue;
        tell_word(&telling->out, 1, telling->program, word);
        const char *more = telling->more[word->number];
        if (more) add(&telling->out, "%s", more);
    }
}
const char *program_told(Program *program, const Command *command, const char *const *given) {
    const size_t room = program->words.length + 1;
    Telling telling = {.program = program, .said = take(room * sizeof *telling.said), .more = take(room * sizeof *telling.more)};
    tell_asked(&telling.out, command, given);
    tell_start(&telling.out, program->top->path);

    add_list(&telling.out, 0, "files");
    const long line = line_asked(command, given);
    if (line == WHOLE_PROGRAM) tell_all(&telling, take(room * sizeof *telling.uses));
    else name_file(&telling, program->top), tell_word_on(&telling, program->top, line);
    tell_glossary(&telling);
    return telling.out.at;
}
