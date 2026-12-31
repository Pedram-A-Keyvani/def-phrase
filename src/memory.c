/* Everything the compiler keeps is in one place: large blocks, given out from the start of each to its
 * end. So what it knows at some moment can be saved and put back, which is how something is tried
 * (`tried`): work that may fail is done in the compiler itself, and then nothing of it is left. */
#include "inside.h"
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
typedef struct { size_t length, used, start, known; } Moment;
static Moment now(void) {
    source_remembers(), kinds_remember(), get_remembers(), hooks_remember();
    Moment m = {blocks_length, blocks_length ? blocks[blocks_length - 1].used : 0, saved_length, variables_length};
    for (size_t i = 0; i < m.length; i++) save(blocks[i].at, blocks[i].used);
    for (size_t i = 0; i < m.known; i++) save(variables[i].at, variables[i].size);
    return m;
}
static void put_back(Moment m) {
    while (blocks_length > m.length) free(blocks[--blocks_length].at);
    Block *last = m.length ? &blocks[m.length - 1] : NULL;
    if (last) memset(last->at + m.used, 0, last->used - m.used), last->used = m.used;
    const char *from = saved + m.start;
    for (size_t i = 0; i < m.length; i++) memcpy(blocks[i].at, from, blocks[i].used), from += blocks[i].used;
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
const char *tried(const char *(*work)(void *), void *given) {
    const Moment before = now();
    Trial this;
    this.outer = trial;
    trial = &this;
    char *volatile said = NULL;
    if (!mark_back(this.back)) said = kept_out(work(given));
    trial = this.outer;
    put_back(before);
    return kept_in(said);
}
const char *apart(const char *(*work)(void *), void *given) {
    const Moment before = now();
    char *said = kept_out(work(given));
    put_back(before);
    return kept_in(said);
}

static void *grown(void *old, size_t length, size_t room, size_t each) {
    if (room > (size_t)-1 / each) out_of_memory();
    void *new = take(room * each);
    if (length) memcpy(new, old, length * each);
    return new; /* the old one stays: someone may still be reading it */
}
void push(List *list, void *item) {
    if (list->length == list->room) {
        list->room = list->room ? list->room * 2 : 8;
        list->at = grown(list->at, list->length, list->room, sizeof *list->at);
    }
    list->at[list->length++] = item;
}
static void add_list(Text *text, const char *format, va_list rest) {
    if (!text->room) text->at = grown(NULL, 0, 64, 1), text->room = 64;
    va_list again;
    va_copy(again, rest);
    size_t left = text->room - text->length;
    int needed = vsnprintf(text->at + text->length, left, format, again); /* most of what is added fits */
    va_end(again);
    if (needed < 0) out_of_memory();
    if ((size_t)needed >= left) {
        while (text->room < text->length + needed + 1) text->room *= 2;
        text->at = grown(text->at, text->length, text->room, 1);
        vsnprintf(text->at + text->length, needed + 1, format, rest);
    }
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
