/* Writing the C of an app. From its first line to its last it is
 *
 *     the libraries of C it is linked with, `dl.h`, and the C that words share
 *     places in the program and texts, which never change
 *     machines: words in C, each as functions                    machines.c
 *     words of lines, each as a function for each of the kinds it is given   functions.c
 *     the program's own lines, in `program`
 *     what runs under a TRY: those functions again, which keep what they hold in a frame   tries.c
 *     `main`
 *
 * A line is written by lines.c, and a word in it by calls.c, or in_place.c when its C goes where it is used. values.c says how a value
 * is held, and who lets go of it. What is known of names before that is worked out by names.c, steps.c and shared.c. */
#include "writer.h"
#include "functions.h"
#include "machines.h"
#include "names.h"
#include "shared.h"

static const char *written(const Text *text) { return text->at ? text->at : ""; }

/* ---- before any function */
static void number_machines(const List *words) {
    int count = 0;
    each(Word, word, words) if (word->does == CCODE) word->c_number = count++;
}
static void add_links(Text *out, const List *links) {
    if (!links->length) return;
    add(out, "%s", LINKS_WITH);
    for (size_t i = 0; i < links->length; i++) {
        bool again = false;
        for (size_t before = 0; before < i; before++) again |= same(links->at[i], links->at[before]);
        if (!again) add(out, "%s ", (char *)links->at[i]);
    }
    add(out, "*/\n");
}
static void write_head(Text *out, const Program *program) {
    add_links(out, &program->links);
    add(out, "#include \"dl.h\"\n");
    each(const Word, word, &program->words) write_c_name(out, word);
    each(const Line, line, &program->shared) as_written(out, &line->below);
}
static void write_machines(Text *out, const List *words) {
    each(const Word, word, words) if (word->does == CCODE && !in_place_word(word)) write_machine(out, word);
}

/* ---- the functions of words */
static void write_prototypes(Writer *w, const List *words) {
    each(const Instance, instance, words) add(&w->out, "%s;\n", signature(w, instance));
}
/* those that run under a TRY, and those they call, and so on */
static void write_tried(Writer *w, const List *words) {
    w->frame.careful = true;
    for (bool more = true; more;) {
        more = false;
        each(Instance, instance, words) {
            if (!instance->careful || instance->written) continue;
            instance->written = more = true;
            add(&w->trying, "%s;\n", signature(w, instance));
            write_function(w, instance);
        }
    }
}

char *translate(Program *program) {
    number_machines(&program->words);
    Writer w = {.program = program, .types = work_out(program)};
    if (!program->reached_only) prove_all(w.types); /* while compiling, what a word needs is asked */
    Text head = {0}, machines = {0};
    write_head(&head, program);
    write_machines(&machines, &program->words);

    List *all = &w.types->instances, words = {0};
    for (size_t i = 1; i < all->length; i++) push(&words, all->at[i]); /* the first is the program's own lines */
    shared_known(w.types);
    each(const Instance, one, all) find_last_reads(one->body);

    declare_shared(&w.out, &program->globals);
    write_prototypes(&w, &words);
    const Text prototypes = w.out;
    w.out = (Text){0};
    each(Instance, one, &words) write_function(&w, one);
    if (all->length != words.length + 1) fail(NULL, "the compiler found a call it had not worked out");
    write_program(&w);
    write_tried(&w, &words);

    Text app = {0};
    add(&app, "%s%s", head.at, written(&w.fixed));
    add(&app, "#line 1 \"words\"\n%s", written(&machines));
    add(&app, "#line 1 \"program\"\n%s%s%s%s", written(&prototypes), written(&w.trying), w.out.at, written(&w.tries));
    add(&app, "int main(void) {\n%sreturn dl_run(program);\n}\n", written(&w.setup));
    return app.at;
}
