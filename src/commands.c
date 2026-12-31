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
static void is_list(Text *out, int depth, const char *name) { add(out, "%d\t%s\tl\t\n", depth, name); }
static void is_table(Text *out, int depth, const char *name) { add(out, "%d\t%s\tt\t\n", depth, name); }

static bool own_line(const Line *line) { return line && line->source && !in_package(line->source->path); }
static void block_told(Text *out, int depth, const List *lines) {
    is_list(out, depth, "block");
    each(Line, line, lines) {
        is_table(out, depth + 1, "");
        is_number(out, depth + 2, "line", line->number), is_text(out, depth + 2, "text", line->text);
        block_told(out, depth + 2, &line->below);
    }
}
static void phrases_told(Text *out, int depth, const Word *word) {
    is_list(out, depth, "phrases");
    for (size_t k = 0; k < word->patterns.length; k++) is_text(out, depth + 1, "", phrase_text(word, k));
}
static const char *between(const Tokens *tokens, int from, int to) {
    Text said = {0};
    add(&said, "%s", "");
    for (int t = from; t < to && t < tokens->length; t++) add(&said, "%s%s", t > from ? " " : "", tokens->at[t].text);
    return said.at;
}
/* what is said in the lines: each phrase, and what it is given in its places */
static void calls_told(Text *out, int depth, const List *statements);
static void node_told(Text *out, int depth, const Line *line, const Tokens *tokens, const Node *node) {
    if (!node) return;
    if (node->what == CALL && tokens) {
        const Word *word = node->word;
        is_table(out, depth, "");
        is_number(out, depth + 1, "line", line->number), is_text(out, depth + 1, "text", between(tokens, node->from, node->to));
        phrases_told(out, depth + 1, word);
        is_table(out, depth + 1, "given");
        for (int n = 0; n < node->length && n < word->takes; n++) {
            const Node *value = node->at[n];
            bool a_name = n == word->naming - 1 || word->written & 1u << n;
            if (value && !a_name && value->to > value->from) is_text(out, depth + 2, word->names[n], between(tokens, value->from, value->to));
        }
    }
    for (int n = 0; node->what == CALL && n < node->length; n++) node_told(out, depth, line, tokens, node->at[n]);
    calls_told(out, depth, &node->block);
}
static void calls_told(Text *out, int depth, const List *statements) {
    each(Statement, statement, statements) {
        Tokens tokens = tokens_of(statement->line, statement->line->text);
        node_told(out, depth, statement->line, own_line(statement->line) ? &tokens : NULL, statement->node);
        calls_told(out, depth, &statement->block);
    }
}
static void word_told(Text *out, int depth, const Word *word, int used) {
    const Line *line = word->line;
    is_table(out, depth, "");
    phrases_told(out, depth + 1, word);
    is_list(out, depth + 1, "headers");
    each(Line, header, &word->headers) is_number(out, depth + 2, "", header->number);
    is_number(out, depth + 1, "line", line->number);
    is_text(out, depth + 1, "language", word->language);
    is_list(out, depth + 1, "places");
    for (int n = 0; n < word->takes; n++) if (!(word->around & 1u << n)) is_text(out, depth + 2, "", word->names[n]);
    is_number(out, depth + 1, "uses", used);
    is_text(out, depth + 1, "origin", line->words_of ? "made by a line" : word->within ? "inside another" : "written");
    Text comment = {0};
    add(&comment, "%s", "");
    const List over = comment_over(line->source->path, line->number);
    for (size_t i = 0; i < over.length; i++) add(&comment, "%s%s", i ? "\n" : "", (const char *)over.at[i]);
    is_text(out, depth + 1, "comment", comment.at);
    block_told(out, depth + 1, word->does == TREE ? &line->below : &(List){0}); /* sentences, not C */
    is_list(out, depth + 1, "calls");
    if (word->body) calls_told(out, depth + 2, &word->body->lines);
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
static const char *program_told(Program *program) {
    Text out = {0};
    Body *main = read_all(program);
    int *uses = take((program->words.length + 1) * sizeof *uses);
    count_uses(program, main, uses);
    const char *top = program->top->path, *slash = strrchr(top, '/'), *start = start_of(app_folder(top));
    is_text(&out, 0, "start", start && same_text(start, slash ? slash + 1 : top) ? top : ""); /* none of a file that is read by itself */
    is_list(&out, 0, "files");
    const List files = own_files(program->top);
    each(Source, file, &files) {
        is_table(&out, 1, ""), is_text(&out, 2, "path", file->path), is_text(&out, 2, "name", name_said(program, file));
        is_list(&out, 2, "vocabulary");
        for (size_t i = 0; i < program->words.length; i++) {
            const Word *word = program->words.at[i];
            if (word->line && word->line->source == file) word_told(&out, 3, word, uses[i] + word->used_while_compiling);
        }
        List lines = {0};
        each(Line, line, &program->main) if (line->source == file) push(&lines, line);
        block_told(&out, 2, &lines);
        is_list(&out, 2, "calls");
        if (file == program->top) calls_told(&out, 3, &main->lines);
    }
    return out.at;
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
int run_command(const Command *command, Program *program) {
    const char *told = program_told(program);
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
