/* Everything the compiler keeps is in one place: large blocks, given out from the start of each to its
 * end. So it can go back to what it knew at some moment, which is how something is tried (`tried`):
 * work that may fail is done in the compiler itself, and then nothing of it is left. */
#include "../inside.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static _Noreturn void out_of_memory(void) { fputs("out of memory\n", stderr); exit(1); }
#ifndef BLOCK_SIZE
#define BLOCK_SIZE ((size_t)1 << 20) /* 1 to find an error in memory: each thing is then in a block of its own */
#endif
typedef struct { char *at; size_t used, room; } Block;
static Block *blocks; /* the last is the one given out from now */
static size_t blocks_length, blocks_room;
static void *sure(void *p) { if (!p) out_of_memory(); return p; }
void *take(size_t size) {
    const size_t each = _Alignof(max_align_t);
    if (size > (size_t)-1 - BLOCK_SIZE) out_of_memory();
    size = size ? (size + each - 1) / each * each : each;
    Block *last = blocks_length ? &blocks[blocks_length - 1] : NULL;
    if (!last || last->room - last->used < size) {
        if (blocks_length == blocks_room) blocks = sure(realloc(blocks, (blocks_room = blocks_room ? 2 * blocks_room : 64) * sizeof *blocks));
        last = &blocks[blocks_length++];
        *last = (Block){NULL, 0, size > BLOCK_SIZE ? size : BLOCK_SIZE};
        last->at = sure(calloc(1, last->room));
    }
    void *p = last->at + last->used;
    last->used += size;
    return p;
}

/* ---- trying */
/* the variables outside the blocks that change while lines are read: each file says its own, before it
 * changes them. FIRST is what was in one then, for a trial it was not known at the start of. */
typedef struct { void *at, *first; size_t size; } Variable;
static Variable *variables;
static size_t variables_length;
void remember(void *at, size_t size) {
    for (size_t i = 0; i < variables_length; i++)
        if (variables[i].at == at) return;
    variables = sure(realloc(variables, (variables_length + 1) * sizeof *variables));
    variables[variables_length++] = (Variable){at, memcpy(sure(malloc(size)), at, size), size};
}
typedef struct Trial { jmp_buf back; struct Trial *outer; } Trial;
static Trial *trial; /* the one going on, or NULL */
bool trying(void) { return trial; }
void give_up(void) { longjmp(trial->back, 1); }
/* what was saved, kept for the next trial: the inner trials' after the outer one's */
static char *saved;
static size_t saved_length, saved_room;
static void save(const void *from, size_t size) {
    if (saved_room - saved_length < size) {
        while (saved_room - saved_length < size) saved_room = saved_room ? 2 * saved_room : BLOCK_SIZE;
        saved = sure(realloc(saved, saved_room));
    }
    memcpy(saved + saved_length, from, size);
    saved_length += size;
}
/* A moment to go back to. What is taken after it is only let go of, so nothing is copied but the variables, and what of the
 * memory from before it is about to change: `changes` keeps that, one after the other, and it is put back from the last. */
typedef struct { size_t length, used, start, changed, known; } Moment;
typedef struct { void *at; size_t size; } Noted;
static Moment last; /* the one that is gone back to first; its `length` is 0 when there is none */
static bool from_before(const void *at) {
    for (size_t i = 0; i < last.length; i++)
        if ((const char *)at >= blocks[i].at && (const char *)at < blocks[i].at + (i + 1 < last.length ? blocks[i].used : last.used)) return true;
    return false;
}
void changes(const void *at, size_t size) {
    if (!last.length || !from_before(at)) return;
    const Noted change = {(void *)at, size};
    save(at, size), save(&change, sizeof change);
}
static void undo(size_t start) {
    while (saved_length > start) {
        Noted change;
        memcpy(&change, saved + (saved_length -= sizeof change), sizeof change);
        memcpy(change.at, saved + (saved_length -= change.size), change.size);
    }
}
#ifdef EACH_CHANGE /* to find an error: all there was is kept too, and what changed with nothing said is told */
static char *all_there_was(Moment m) {
    size_t size = 0;
    for (size_t i = 0; i < m.length; i++) size += i + 1 < m.length ? blocks[i].used : m.used;
    char *all = sure(malloc(size + 1)), *at = all;
    for (size_t i = 0; i < m.length; i++) memcpy(at, blocks[i].at, i + 1 < m.length ? blocks[i].used : m.used), at += i + 1 < m.length ? blocks[i].used : m.used;
    return all;
}
static void same_as(Moment m, char *all) {
    const char *at = all;
    for (size_t i = 0; i < m.length; i++) {
        const size_t used = i + 1 < m.length ? blocks[i].used : m.used;
        if (memcmp(at, blocks[i].at, used)) fputs("memory from before a try was changed, and `changes` was not told\n", stderr), abort();
        at += used;
    }
    free(all);
}
#endif
static Moment now(void) {
    source_remembers(), kinds_remember(), packages_remember(), hooks_remember();
    Moment m = {blocks_length, blocks_length ? blocks[blocks_length - 1].used : 0, saved_length, 0, variables_length};
    for (size_t i = 0; i < m.known; i++) save(variables[i].at, variables[i].size);
    m.changed = saved_length;
    return m;
}
static void put_back(Moment m) {
    undo(m.changed);
    while (blocks_length > m.length) free(blocks[--blocks_length].at);
    Block *open = m.length ? &blocks[m.length - 1] : NULL;
    if (open) memset(open->at + m.used, 0, open->used - m.used), open->used = m.used;
    const char *from = saved + m.start;
    for (size_t i = 0; i < m.known; i++) memcpy(variables[i].at, from, variables[i].size), from += variables[i].size;
    for (size_t i = m.known; i < variables_length; i++) memcpy(variables[i].at, variables[i].first, variables[i].size);
    saved_length = m.start;
}
/* a text where putting back does not reach, and then where all else is */
static char *kept_out(const char *text) { return text ? strcpy(sure(malloc(strlen(text) + 1)), text) : NULL; }
static const char *kept_in(char *text) {
    if (!text) return NULL;
    const char *kept = copy(text, strlen(text));
    free(text);
    return kept;
}
static const char *gone_back(const char *(*work)(void *), void *given, bool may_fail) {
    const Moment before = now(), outer = last;
#ifdef EACH_CHANGE
    char *all = all_there_was(before);
#endif
    last = before;
    Trial this;
    char *volatile said = NULL;
    if (may_fail) this.outer = trial, trial = &this;
    if (!may_fail || !mark_back(this.back)) said = kept_out(work(given));
    if (may_fail) trial = this.outer;
    put_back(before);
    last = outer;
#ifdef EACH_CHANGE
    same_as(before, all);
#endif
    return kept_in(said);
}
const char *tried(const char *(*work)(void *), void *given) { return gone_back(work, given, true); }
const char *apart(const char *(*work)(void *), void *given) { return gone_back(work, given, false); }

static void *grown(void *old, size_t length, size_t room, size_t each) {
    if (room > (size_t)-1 / each) out_of_memory();
    void *new = take(room * each);
    if (length) memcpy(new, old, length * each);
    return new; /* the old one stays: someone may still be reading it */
}
void push(List *list, void *item) {
    if (last.length) changes(list, sizeof *list);
    if (list->length == list->room) {
        list->room = list->room ? list->room * 2 : 8;
        list->at = grown(list->at, list->length, list->room, sizeof *list->at);
    }
    else if (last.length) changes(&list->at[list->length], sizeof *list->at);
    list->at[list->length++] = item;
}
static void room_for(Text *text, size_t more) { /* and for the end */
    if (!text->room) text->at = grown(NULL, 0, 64, 1), text->room = 64;
    if (text->room - text->length > more) return;
    while (text->room - text->length <= more) text->room *= 2;
    text->at = grown(text->at, text->length, text->room, 1);
}
static void add_letters(Text *text, const char *from, size_t length) {
    room_for(text, length);
    memcpy(text->at + text->length, from, length);
    text->length += length;
}
static void add_number(Text *text, unsigned long long n, bool below) {
    char digits[24], *at = digits + sizeof digits;
    do *--at = '0' + n % 10; while (n /= 10);
    if (below) *--at = '-';
    add_letters(text, at, digits + sizeof digits - at);
}
/* `%s`, `%.*s`, `%c`, `%d` and `%zu`, which are nearly all that is asked for, without the C library's reading of the format; false, with
 * nothing added, when there is another in it */
static bool added_at_once(Text *text, const char *format, va_list rest) {
    const size_t before = text->length;
    for (const char *f = format, *next; *f; f = next) {
        size_t as_it_is = 0;
        while (f[as_it_is] && f[as_it_is] != '%') as_it_is++;
        if (as_it_is) add_letters(text, f, as_it_is);
        next = f + as_it_is;
        if (!*next) break;
        next += 2;
        switch (next[-1]) {
        case 's': { const char *said = va_arg(rest, const char *); if (!said) said = "(null)"; add_letters(text, said, strlen(said)); break; }
        case 'c': { const char letter = (char)va_arg(rest, int); add_letters(text, &letter, 1); break; }
        case 'd': { const int n = va_arg(rest, int); add_number(text, n < 0 ? -(unsigned long long)n : (unsigned long long)n, n < 0); break; }
        case 'z':
            if (*next != 'u') return text->length = before, false;
            next++, add_number(text, va_arg(rest, size_t), false); break;
        case '.': { /* no more letters than it is said, and none after its end */
            if (next[0] != '*' || next[1] != 's') return text->length = before, false;
            next += 2;
            const int most = va_arg(rest, int);
            const char *said = va_arg(rest, const char *);
            add_letters(text, said, most < 0 ? strlen(said) : strnlen(said, most));
            break;
        }
        case '%': add_letters(text, "%", 1); break;
        default: text->length = before; return false;
        }
    }
    room_for(text, 0), text->at[text->length] = 0;
    return true;
}
static void add_list(Text *text, const char *format, va_list rest) {
    if (last.length && from_before(text)) changes(text, sizeof *text), changes(text->at + text->length, text->room - text->length);
    va_list again;
    va_copy(again, rest);
    const bool done = added_at_once(text, format, again);
    va_end(again);
    if (done) return;
    va_copy(again, rest);
    const int needed = vsnprintf(NULL, 0, format, again);
    va_end(again);
    if (needed < 0) out_of_memory();
    room_for(text, needed);
    vsnprintf(text->at + text->length, (size_t)needed + 1, format, rest);
    text->length += needed;
}
void add(Text *text, const char *format, ...) { va_list rest; va_start(rest, format); add_list(text, format, rest); va_end(rest); }
char *form(const char *format, ...) {
    Text text = {0};
    va_list rest; va_start(rest, format); add_list(&text, format, rest); va_end(rest);
    return text.at;
}
bool same_text(const char *a, const char *b) { return !strcmp(a, b); }
char *copy(const char *from, size_t length) {
    char *new = take(length + 1);
    memcpy(new, from, length);
    return new;
}
