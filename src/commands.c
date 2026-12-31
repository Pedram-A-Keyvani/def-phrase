/* A command told in def-phrase: `hook command NAME from FILE`, with what it does under it. FILE is read only when somebody asks
 * for the command, so a library may have as many as it likes, and no program is compiled slower for them. The lines are an app of
 * their own, built once and kept; it is given the program, as the kernel has it, in the records that `self` travels in. */
#include "inside.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the program as records: how deep, the name, the kind, the value */
static void is_text(Text *out, int depth, const char *name, const char *value) { add(out, "%d\t%s\ts\t%s\n", depth, name, escaped(value)); }
static void is_number(Text *out, int depth, const char *name, size_t value) { add(out, "%d\t%s\ti\t%zu\n", depth, name, value); }
static void is_truth(Text *out, int depth, const char *name, bool value) { add(out, "%d\t%s\tb\t%d\n", depth, name, value); }
static void is_list(Text *out, int depth, const char *name) { add(out, "%d\t%s\tl\t\n", depth, name); }
static void is_table(Text *out, int depth, const char *name) { add(out, "%d\t%s\tt\t\n", depth, name); }

static void texts_told(Text *out, int depth, const char *name, const List *texts) {
    is_list(out, depth, name);
    each(char, text, texts) is_text(out, depth + 1, "", text);
}
static void block_told(Text *out, int depth, const List *lines) {
    is_list(out, depth, "block");
    each(Line, line, lines) {
        is_table(out, depth + 1, "");
        is_number(out, depth + 2, "line", line->number), is_text(out, depth + 2, "text", line->text);
        block_told(out, depth + 2, &line->below);
    }
}

/* What a sentence says: a number, a text or a name as it is written, or a phrase, with what is in its places. */
typedef struct { const Line *line; Tokens tokens; int *said; /* 1 for each word that is said, by its number */ } Telling;
static const char *written_between(const Telling *telling, int from, int to) { /* two letters of the line */
    return to > from ? copy(telling->line->text + from, to - from) : "";
}
static int starts_at(const Telling *telling, int token) { return telling->tokens.at[token].at; }
static int ends_at(const Telling *telling, int token) { return telling->tokens.at[token - 1].at + telling->tokens.at[token - 1].length; }
static void sentences_told(Text *out, int depth, const char *name, const List *statements, const List *more, int *said);
/* the place of WORD that stands at token T of what NODE says, or -1 */
static int place_at(const Node *node, int t) {
    for (int n = 0; n < node->length && n < node->word->takes; n++) {
        const Node *value = node->at[n];
        if (value && value->what != BLOCK && value->from == t && value->to > t && value->to <= node->to) return n;
    }
    return -1;
}
static void said_told(Text *out, int depth, const char *name, const Node *node, const Telling *telling) {
    const int to = node->to < telling->tokens.length ? node->to : telling->tokens.length;
    if (node->what != CALL) {
        is_text(out, depth, name, node->from < to ? written_between(telling, starts_at(telling, node->from), ends_at(telling, to)) : "");
        return;
    }
    const Word *word = node->word;
    if (word->number >= 0) telling->said[word->number] = 1;
    is_table(out, depth, name), is_text(out, depth + 1, "word", form("%d", word->number));
    is_list(out, depth + 1, "written"); /* what is written, and the names of the places in it, by turns */
    int at = node->from < to ? starts_at(telling, node->from) : 0;
    for (int t = node->from, n; t < to; t++) {
        if ((n = place_at(node, t)) < 0) continue;
        is_text(out, depth + 2, "", written_between(telling, at, starts_at(telling, t))), is_text(out, depth + 2, "", word->names[n]);
        t = node->at[n]->to - 1, at = ends_at(telling, t + 1);
    }
    is_text(out, depth + 2, "", node->from < to ? written_between(telling, at, ends_at(telling, to)) : "");
    is_table(out, depth + 1, "given");
    for (int t = node->from, n; t < to; t++)
        if ((n = place_at(node, t)) >= 0) said_told(out, depth + 2, word->names[n], node->at[n], telling), t = node->at[n]->to - 1;
    is_table(out, depth + 1, "under"); /* the places that are lines */
    for (int n = 0; n < node->length && n < word->takes; n++)
        if (node->at[n] && node->at[n]->what == BLOCK) sentences_told(out, depth + 2, word->names[n], &node->at[n]->block, NULL, telling->said);
}
static void sentences_told(Text *out, int depth, const char *name, const List *statements, const List *more, int *said) {
    const List *parts[] = {statements, more};
    is_list(out, depth, name);
    for (int p = 0; p < 2 && parts[p]; p++)
        each(Statement, statement, parts[p]) {
            if (!statement->node) continue;
            const Telling telling = {statement->line, tokens_of(statement->line, statement->line->text), said};
            is_table(out, depth + 1, "");
            is_number(out, depth + 2, "line", statement->line->number), is_text(out, depth + 2, "text", statement->line->text);
            if (statement->line->source && in_package(statement->line->source->path)) is_text(out, depth + 2, "path", statement->line->source->path);
            is_truth(out, depth + 2, "asks", statement->question);
            said_told(out, depth + 2, "says", statement->node, &telling);
            sentences_told(out, depth + 2, "sentences", &statement->block, &statement->node->block, said);
        }
}

static const char *comment_said(const Line *line) {
    const List over = comment_over(line->source->path, line->number);
    Text comment = {0};
    add(&comment, "%s", "");
    for (size_t i = 0; i < over.length; i++) add(&comment, "%s%s", i ? "\n" : "", (const char *)over.at[i]);
    return comment.at;
}
/* where a word starts: a word of more phrases has a line for each */
static const Line *first_line(const Word *word) { return word->headers.length ? word->headers.at[0] : word->line; }
/* a word that somebody says: how it is said and what it is, wherever it comes from */
static void word_told(Text *out, int depth, const Program *program, const Word *word) {
    List phrases = {0}, gives = {0}, places = {0}, under = {0};
    for (size_t k = 0; k < word->patterns.length; k++) push(&phrases, (void *)phrase_text(word, k));
    for (int n = 0; n < word->takes; n++) {
        if (!(word->around & 1u << n)) push(&places, (void *)word->names[n]);
        if (block_places(word) & 1u << n) push(&under, (void *)word->names[n]);
    }
    each(Version, version, &word->versions) if (version->gives) push(&gives, (void *)version->gives);
    is_table(out, depth, form("%d", word->number));
    texts_told(out, depth + 1, "phrases", &phrases), texts_told(out, depth + 1, "places", &places), texts_told(out, depth + 1, "holds", &under);
    is_text(out, depth + 1, "language", word->language);
    is_text(out, depth + 1, "body", word->written ? "made anew" : word->does == TREE ? "sentences" : "C");
    is_text(out, depth + 1, "sets", word->naming ? word->names[word->naming - 1] : ""), is_truth(out, depth + 1, "ends", word->ends);
    texts_told(out, depth + 1, "gives", &gives);
    const Line *first = first_line(word);
    if (!first) return;
    is_number(out, depth + 1, "line", first->number), is_text(out, depth + 1, "comment", comment_said(first));
    int before = 0, all = 0; /* of the words that its line makes, one for each sign as they may be */
    each(Word, other, &program->words) {
        const Line *line = first_line(other);
        if (line && line->number == first->number && line->source == first->source) before += other->number < word->number, all++;
    }
    is_number(out, depth + 1, "place", before + 1), is_number(out, depth + 1, "made", all);
}
/* and what more there is of one that the program defines */
static void own_word_told(Text *out, int depth, const Word *word, int uses, int *said) {
    is_list(out, depth, "headers");
    each(Line, header, &word->headers) is_number(out, depth + 1, "", header->number);
    if (uses >= 0) is_number(out, depth, "uses", uses);
    is_text(out, depth, "origin", word->line->words_of ? "made by a line" : word->within ? "inside another" : "written");
    block_told(out, depth, word->does == TREE ? &word->line->below : &(List){0}); /* sentences, not C */
    sentences_told(out, depth, "sentences", word->body ? &word->body->lines : &(List){0}, NULL, said);
}
/* the files of the program's own package that it reaches, the one it starts in first */
static List own_files(Source *top) {
    List files = {0};
    push(&files, top);
    for (size_t i = 0; i < files.length; i++)
        each(Source, used, &((const Source *)files.at[i])->uses) {
            bool known = in_package(used->path);
            each(Source, file, &files) known |= file == used;
            if (!known) push(&files, used);
        }
    return files;
}
/* a file as errors name it */
static const char *name_said(const Program *program, const Source *file) {
    each(Word, word, &program->words) if (word->line && word->line->source == file) return word->line->file;
    each(Line, line, &program->main) if (line->source == file) return line->file;
    return file->path;
}
/* ---- what a command is asked: `describe --json LINE` may have `--json`, and has one word more */
static bool is_option(const char *word) { return !strncmp(word, "--", 2); }
static const char *usage_of(const Command *command) {
    Text said = {0};
    add(&said, "write `def-phrase %s", command->name);
    each(char, word, &command->takes) add(&said, is_option(word) ? " [%s]" : " %s", word);
    add(&said, " [PROGRAM]`");
    return said.at;
}
static void asked_told(Text *out, const Command *command, const char *const *asked) {
    is_table(out, 0, "asked");
    int n = 1;
    each(char, word, &command->takes) {
        bool given = asked[n] && (!is_option(word) || same_text(word, asked[n]));
        if (is_option(word)) is_truth(out, 1, word, given);
        else if (given && !is_option(asked[n])) is_text(out, 1, word, asked[n]);
        else fail(NULL, "%s", usage_of(command));
        n += given;
    }
    if (asked[n] && !command->takes.length) fail(NULL, "there is no file or folder called %s here", asked[n]);
    if (asked[n]) fail(NULL, "%s", usage_of(command));
}
/* What a command is told: a word is told once, with those that are said in what is told. */
typedef struct { const Program *program; Text out; int *said, *uses; const char **more; /* by a word's number; `uses` is NULL when not all is read */ } Told;
static void vocabulary_told(Told *told, const Source *file, long line) { /* the words of a file, or the one that starts at the line */
    is_list(&told->out, 2, "vocabulary");
    each(Word, word, &told->program->words) {
        if (!word->line || word->line->source != file) continue;
        bool there = !line;
        each(Line, header, &word->headers) there |= header->number == line;
        if (!there) continue;
        if (line) read_alone((Program *)told->program, (Word *)word);
        Text more = {0};
        own_word_told(&more, 2, word, told->uses ? told->uses[word->number] + word->used_while_compiling : -1, told->said);
        told->said[word->number] = 1, told->more[word->number] = more.at;
        is_text(&told->out, 3, "", form("%d", word->number));
        if (line) return;
    }
}
static void file_told(Told *told, const Source *file, const Body *main, long line) { /* no MAIN when the command is asked about a line */
    is_table(&told->out, 1, "");
    is_text(&told->out, 2, "path", file->path), is_text(&told->out, 2, "name", name_said(told->program, file));
    vocabulary_told(told, file, line);
    if (!main) return;
    List lines = {0}, statements = {0};
    each(Line, own, &told->program->main) if (own->source == file) push(&lines, own);
    each(Statement, statement, &main->lines) if (statement->line->source == file) push(&statements, statement);
    block_told(&told->out, 2, &lines);
    sentences_told(&told->out, 2, "sentences", &statements, NULL, told->said);
}
static void glossary_told(Told *told) {
    is_table(&told->out, 0, "glossary");
    each(Word, word, &told->program->words) {
        if (!told->said[word->number]) continue;
        word_told(&told->out, 1, told->program, word);
        if (told->more[word->number]) add(&told->out, "%s", told->more[word->number]);
    }
}
/* the number of the line that the command is asked about, 0 when it is asked about the program, or a word that is no number */
static long line_asked(const Command *command, const char *const *asked) {
    int n = 1;
    each(char, word, &command->takes) {
        if (same_text(word, "LINE")) return strtol(asked[n], NULL, 10);
        n += !is_option(word) || same_text(word, asked[n]);
    }
    return 0;
}
static bool takes_line(const Command *command) {
    each(char, word, &command->takes) if (same_text(word, "LINE")) return true;
    return false;
}
static const char *program_told(Program *program, const Command *command, const char *const *asked) {
    const size_t room = program->words.length + 1;
    Told told = {program, {0}, take(room * sizeof(int)), NULL, take(room * sizeof(char *))};
    asked_told(&told.out, command, asked);
    const char *top = program->top->path, *slash = strrchr(top, '/'), *start = start_of(app_folder(top));
    is_text(&told.out, 0, "start", start && same_text(start, slash ? slash + 1 : top) ? top : ""); /* none of a file that is read by itself */
    is_list(&told.out, 0, "files");
    if (takes_line(command)) { /* one word, so no other is read: it takes no longer in a large program */
        const long line = line_asked(command, asked);
        file_told(&told, program->top, NULL, line > 0 ? line : -1);
    } else {
        const Body *main = read_all(program);
        count_uses(program, main, told.uses = take(room * sizeof(int)));
        const List files = own_files(program->top);
        each(Source, file, &files) file_told(&told, file, main, 0);
    }
    glossary_told(&told);
    return told.out.at;
}

/* ---- the app that a command is. It is as it was while none of its files changed, so those are kept beside it, each with the
 * number its text had: `NUMBER PATH`, and first the app */
static unsigned long long number_of(const char *path) { return hash_of(contents(path), HASH); }
static const char *line_at(const char **at) {
    const char *line = next_line(at);
    return line ? copy(line, strcspn(line, "\r\n")) : NULL;
}
static const char *kept_app(const char *kept) {
    size_t length;
    const char *at = is_there(kept) ? bytes_of(kept, &length) : NULL, *app = at ? line_at(&at) : NULL;
    if (!app || !is_there(app)) return NULL;
    for (const char *line; (line = line_at(&at));) {
        const char *path = line + strcspn(line, " ") + 1;
        if (!is_there(path) || number_of(path) != strtoull(line, NULL, 16)) return NULL;
    }
    used_now(app);
    return app;
}
static void files_kept(Text *out, const Source *file, List *seen) {
    each(Source, had, seen) if (had == file) return;
    push(seen, (void *)file);
    add(out, "%016llx %s\n", number_of(file->path), file->path);
    each(Source, used, &file->uses) files_kept(out, used, seen);
}
typedef struct { const Command *command; const char *kept; } Making;
static const char *made_app(void *given) {
    const Making *making = given;
    const Command *command = making->command;
    Program *program = load_command(command);
    program->reached_only = true;
    const char *c = translate(program), *wrong = form("the command `%s` does not compile", command->name);
    const char *app = kept_program("command", 20, c, "-O0", command->line, wrong);
    if (!app) { /* nothing can be kept here */
        app = program_file(form("%s/command", temporary_folder()));
        return build_c(c, app, "-O0") ? app : (fail(command->line, "%s", wrong), NULL);
    }
    Text out = {0};
    List seen = {0};
    add(&out, "%s\n", app);
    files_kept(&out, program->top, &seen);
    const char *runtime[] = {"dl.c", "dl.h"};
    for (int i = 0; i < 2; i++) {
        const char *path = form("%s/runtime/%s", kernel_home(), runtime[i]);
        add(&out, "%016llx %s\n", number_of(path), path);
    }
    write_whole(making->kept, out.at, out.length);
    return app;
}
int run_command(const Command *command, Program *program, const char *const *asked) {
    const char *told = program_told(program, command, asked);
    unsigned long long hash = hooks_hash(hash_of(command->file, hash_of(kernel_home(), hash_of(BUILD, HASH))));
    const char *kept = form("%s/command-%016llx.files", cache_folder(), hash_of(lines_text(&command->line->below), hash));
    const char *app = kept_app(kept);
    if (!app) app = apart(made_app, &(Making){command, kept});
    const char *state = own(form("%s/asked", cache_folder()));
    write_whole(state, told, strlen(told));
    environment("DEF_PHRASE_STATE", state);
    List run = {0};
    push(&run, (void *)app);
    int status = start(&run, NULL, NULL);
    remove(state);
    return status;
}
