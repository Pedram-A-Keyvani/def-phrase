/* `resources`, a line of its own with a name on each line under it: what the file uses. It is read before the other lines
 * wherever it stands, so a page can end with it.
 *
 *     resources
 *         lib/lists                every file of it: its words and its entries
 *         tax from shop            one shared name of a file; `tax as vat from shop` calls it vat here
 *         lib/kernel as self       the lines reach the kernel by that name
 */
#include <string.h>
#include "resources.h"
#include "files.h"
#include "texts.h"

/* ---- who sees what */
bool uses(const Source *file, const Source *home) { return file == home || (file && has_item(&file->uses, home)); }
bool reaches(const Entry *entry, const Line *line) {
    return !line || uses(line->source, entry->home) || (line->also && uses(line->also, entry->home));
}
static const Package *package_at(const Source *source) {
    if (!source->package) {
        changes(&source->package, sizeof source->package);
        ((Source *)source)->package = package_of(source->path);
    }
    return source->package;
}
static bool is_in(const Line *line, const Word *word) {
    const Word *in = line->within;
    while (in && in != word) in = in->within;
    return in;
}
bool sees(const Line *line, const Word *word) {
    const Source *here = line->source, *home = word->line->source, *also = line->words_of;
    if (word->within) return is_in(line, word->within); /* only what is in the same word says it */
    if (here == home) return true;
    if (word->own && package_at(here) != package_at(home) && (!also || package_at(also) != package_at(home)))
        return false; /* a step of its package's words, which other packages do not see */
    return line->sees_all || (also && uses(also, home)) || uses(here, home);
}
_Noreturn void fail_unused(const Line *line, const Entry *entry) {
    /* a language by its own file, not all the languages of its folder */
    const char *file = entry->home->path, *use = same(entry->kind, "language") ? use_file(line->file, file) : use_name(line->file, file);
    const char *needed = form("the resource `%s`", use), *more = more_uses(line->file, line->number, needed);
    fail(line, "cannot read this sentence without %s%s%s", needed, *more ? "; the file also needs " : "", more);
}

/* ---- `NAME from FILE`, `NAME as OTHER from FILE`: one shared name of the file, no words */
typedef struct { const Line *line; const char *name, *as, *file; } Wanted;

static Wanted wanted(const Line *line, const char *text, const char *from) {
    const Line plain = {.file = line->file, .text = line->text, .number = line->number}; /* names, whatever signs are in them */
    const Tokens said = tokens_of(&plain, copy(text, from - text));
    bool renamed = said.length == 3 && same(said.at[1].text, "as");
    if (said.length != 1 && !renamed) fail(line, "write `NAME from FILE` or `NAME as OTHER from FILE`");
    return (Wanted){line, said.at[0].text, said.at[renamed ? 2 : 0].text, from + strlen(" from ")};
}
static Global *shared_by(const Program *program, const List *files, const Wanted *wanted) {
    const Line *line = wanted->line;
    Global *found = NULL;
    each(Source, source, files) {
        each(Global, global, &program->globals) {
            if (global->home == source && same(global->name, wanted->name)) {
                if (found && found != global) fail(line, "%s shares `%s` twice", wanted->file, wanted->name);
                found = global;
            }
            if (global->home == line->source && same(global->name, wanted->as))
                fail(line, "this file shares a `%s` already: write `%s as OTHER from %s`", wanted->as, wanted->name, wanted->file);
        }
    }
    return found;
}
/* FILE may use this one back: then its resources are read, and its lines not yet */
static _Noreturn void not_shared(const List *files, const Wanted *wanted) {
    each(const Source, source, files) {
        if (source->read || !source->using) continue;
        fail(wanted->line, "%s and this file use each other (its line %d, `%s`), so neither can take a name the other shares: share `%s` in a file of its own, which both use",
             wanted->file, source->using->number, source->using->text, wanted->name);
    }
    fail(wanted->line, "%s shares no `%s`", wanted->file, wanted->name);
}
static List load_each(Loading *loading, const Line *line, const char *name) { /* of Source */
    const List paths = files_named(line, name);
    List files = {0};
    each(const char, path, &paths) push(&files, load_file(loading, path, A_LIBRARY));
    return files;
}
static void take_name(Loading *loading, const Line *line, const char *text, const char *from) {
    const Wanted name = wanted(line, text, from);
    const List files = load_each(loading, line, name.file);
    Global *found = shared_by(loading->program, &files, &name);
    if (!found) not_shared(&files, &name);
    List *takes = &line->source->takes;
    each(const Take, other, takes)
        if (same(other->name, name.as) && other->global != found) fail(line, "`%s` is taken already: write `%s as OTHER from %s`", name.as, name.name, name.file);
    Take *made = take(sizeof *made);
    *made = (Take){name.as, found};
    push(takes, made);
}

/* ---- `PACKAGE/kernel`, `PACKAGE/kernel as NAME`: the file reaches the kernel by that name */
static bool use_kernel(Loading *loading, const Line *line, const char *text) {
    const char *as = strstr(text, " as ");
    const char *target = as ? copy(text, as - text) : text, *name = as ? as + strlen(" as ") : "kernel";
    if (!same(last_name(target), "kernel")) return false;
    for (const char *c = name; *c; c++) if (!is_name_char(*c)) fail(line, "write `.../kernel` or `.../kernel as NAME`, with one word for NAME");
    line->source->kernel = name;
    const List files = load_each(loading, line, target);
    each(Source, source, &files) push(&line->source->uses, source);
    return true;
}

/* ---- `NAME`: the words and entries of its files */
/* what one file of a folder declares, another may not declare again */
static void declared_once(const Loading *loading, const Line *line, const List *files) {
    const List *entries = &loading->entries;
    for (size_t i = 0; i < entries->length; i++) {
        const Entry *first = entries->at[i];
        if (!has_item(files, first->home)) continue;
        for (size_t j = i + 1; j < entries->length; j++) {
            const Entry *second = entries->at[j];
            if (second->home == first->home || !same(first->kind, second->kind) || !same(first->name, second->name) || !has_item(files, second->home)) continue;
            fail(line, "`%s %s` is declared in %s and in %s", same(first->kind, "flag") ? "statement" : first->kind, first->name, first->home->path, second->home->path);
        }
    }
}
static void use_files(Loading *loading, const Line *line, const char *name) {
    const List paths = files_named(line, name);
    List files = {0};
    each(const char, path, &paths) {
        Source *source = load_file(loading, path, A_LIBRARY);
        push(&files, source);
        push(&line->source->uses, source); /* at once: the next one may use this file back */
    }
    if (files.length > 1) declared_once(loading, line, &files);
}

static void use_resource(Loading *loading, const Line *line) {
    const char *text = line->text;
    const Tokens written = tokens_of(line, text); /* without a comment at its end */
    const Token *last = written.length ? &written.at[written.length - 1] : NULL;
    if (last) text = copy(text, last->at + last->length);
    const char *from = strstr(text, " from ");
    if (from) take_name(loading, line, text, from);
    else if (!use_kernel(loading, line, text)) use_files(loading, line, text);
}

/* ---- the lines under `resources` */
static void add_names(List *names, const Line *line) {
    if (!line->below.length) fail(line, "nothing is under `resources`: write what the file uses there, a name on each line, like `shapes` for shapes.def");
    if (line->about && line->about < line->below.length) fail(line->below.at[line->about], "this indentation matches no line above");
    each(Line, one, &line->below) {
        const char *name;
        if (starts(one->text, "use", &name)) fail(one, "a line under `resources` is only the name: `%s`", name);
        if (one->below.length) fail(one->below.at[0], "a line under `resources` is one name, with nothing under it");
        push(names, one);
    }
}
void use_resources(Page *page) {
    List names = {0}, rest = {0};
    each(Line, line, &page->lines) {
        if (same(line->text, "resources") || same(line->text, "Resources")) add_names(&names, line);
        else push(&rest, line);
    }
    page->lines = rest;
    each(Line, line, &names) page->source->using = line, use_resource(page->loading, line);
    page->source->using = NULL;
}
void no_use(const Line *line, bool is_program) {
    const char *name;
    if (!starts(line->text, "use", &name)) return;
    bool looks_like_a_file = strchr(copy(name, strcspn(name, " ")), '/') || strstr(name, " from "); /* a program may have a word `use ...` */
    if (is_program && !looks_like_a_file) return;
    fail(line, "what a file uses is under `resources`, at its end: a line `resources`, and `%s` indented under it", name);
}
