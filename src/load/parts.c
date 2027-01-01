/* What is written under a word's first line. The lines right under it and further in than the rest say something of it: a flag, or a
 * question, which whoever uses the word shows first. The rest is its body, and what always holds goes last, under the title a
 * library declares for it (`statement NAME`, whose hook sets `LINE["title of"]` to "proofs"). */
#include <string.h>
#include "parts.h"
#include "entries.h"
#include "resources.h"
#include "texts.h"

/* ---- titles */
const char *title_of(const Program *program) {
    each(Declared, entry, &program->declared) if (entry->title && same(entry->title, PROOFS)) return entry->name;
    return "";
}
const List *titled(const Word *word, const char *of) {
    each(Titled, one, &word->titled) if (same(one->of, of)) return &one->lines;
    return NULL;
}
/* what LINE is the title of, as a file that HEADER is in may write it; NULL when it is none */
static const char *title_here(const Loading *loading, const Line *header, const Line *line) {
    if (!is_title(line->text)) return NULL;
    Text there = {0};
    each(Entry, entry, &loading->entries) {
        if (!entry->title || !reaches(entry, header)) continue;
        if (same(line->text, entry->name)) return entry->title;
        add(&there, "%s`%s`", there.length ? " or " : "", entry->name);
    }
    if (there.length) fail(line, "`%s` is no title: only %s is one, after the body. What is said of the phrase goes over the body, further in than it", line->text, there.at);
    return NULL;
}
static void none_empty(const Titled *title) {
    if (title && !title->lines.length) fail(title->title, "`%s` has no lines under it", title->title->text);
}
static Titled *new_title(const Parts *parts, const Titled *before, const Line *line, const char *of) {
    if (line->below.length) fail(line->below.at[0], "the lines of `%s` go right under it, not further in", line->text);
    each(Titled, other, &parts->titled) if (same(other->title->text, line->text)) fail(line, "`%s` is here twice", line->text);
    none_empty(before);
    if (!parts->body.length) fail(line, "the lines of the body go over `%s`", line->text);
    Titled *title = take(sizeof *title);
    *title = (Titled){of, line, {0}};
    return title;
}

/* ---- what is said of the word */
static void add_said(Loading *loading, Parts *parts, const Line *header, Line *line) {
    if (line->below.length) fail(line->below.at[0], "what is said of a word is a line for each thing, with nothing under it");
    if (!line->also) line->also = header->also;
    Hook none; /* what its names take is asked again when it runs */
    bool flag = written_by(loading, line, "flag", line, &none);
    const Entry *hidden = flag ? NULL : written_by(loading, NULL, "flag", line, &none);
    if (hidden) fail_unused(line, hidden);
    push(flag ? &parts->flags : &parts->needs, line);
}

Parts parts_of(Loading *loading, const Line *header, Has has) {
    Parts parts = {0};
    Titled *title = NULL;
    size_t about = has == HAS_BODY ? header->about : header->below.length; /* how many lines say something of it */
    for (size_t i = 0; i < header->below.length; i++) {
        Line *line = header->below.at[i];
        if (i < about) { add_said(loading, &parts, header, line); continue; }
        const char *of = title_here(loading, header, line);
        if (of) push(&parts.titled, title = new_title(&parts, title, line, of));
        else push(title ? &title->lines : &parts.body, line);
    }
    none_empty(title);
    return parts;
}
Line *without_flag(const Line *header, const Line *flag) {
    Line *made = take(sizeof *made);
    *made = *header, made->below = (List){0};
    each(Line, line, &header->below) if (line != flag) push(&made->below, line);
    if (made->about) made->about--;
    return made;
}
