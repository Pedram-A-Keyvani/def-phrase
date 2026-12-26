/* Everything the compiler keeps is in one place: large blocks, given out from the start of each to its
 * end. So what it knows at some moment can be saved and put back, which is how something is tried
 * (`tried`): work that may fail is done in the compiler itself, and then nothing of it is left. */
#include "def-phrase.h"
#include <setjmp.h>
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
/* the variables outside the blocks that change while lines are read: each file says its own */
typedef struct { void *at; size_t size; } Variable;
static Variable *variables;
static size_t variables_length;
void remember(void *at, size_t size) {
    for (size_t i = 0; i < variables_length; i++)
        if (variables[i].at == at) return;
    variables = sure(realloc(variables, (variables_length + 1) * sizeof *variables));
    variables[variables_length++] = (Variable){at, size};
}
typedef struct Trial { jmp_buf back; struct Trial *outer; } Trial;
static Trial *trial; /* the one going on, or NULL */
bool trying(void) { return trial; }
void give_up(void) { longjmp(trial->back, 1); }
void trial_kept(void) { trial = NULL; }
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
const char *tried(const char *(*work)(void *), void *given) {
    source_remembers(), kinds_remember(), get_remembers();
    const size_t length = blocks_length, used = length ? blocks[length - 1].used : 0, start = saved_length;
    for (size_t i = 0; i < length; i++) save(blocks[i].at, blocks[i].used);
    for (size_t i = 0; i < variables_length; i++) save(variables[i].at, variables[i].size);
    const size_t known = variables_length;
    Trial this;
    this.outer = trial;
    trial = &this;
    char *volatile said = NULL; /* what the work gave, where putting back does not reach */
    if (!setjmp(this.back)) {
        const char *gave = work(given);
        if (gave) said = strcpy(sure(malloc(strlen(gave) + 1)), gave);
    }
    trial = this.outer;
    while (blocks_length > length) free(blocks[--blocks_length].at);
    if (length) memset(blocks[length - 1].at + used, 0, blocks[length - 1].used - used), blocks[length - 1].used = used;
    const char *from = saved + start;
    for (size_t i = 0; i < length; i++) memcpy(blocks[i].at, from, blocks[i].used), from += blocks[i].used;
    for (size_t i = 0; i < known; i++) memcpy(variables[i].at, from, variables[i].size), from += variables[i].size;
    saved_length = start;
    if (!said) return NULL;
    const char *kept = copy(said, strlen(said));
    free(said);
    return kept;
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
    va_list again;
    va_copy(again, rest);
    int needed = vsnprintf(NULL, 0, format, again);
    va_end(again);
    if (needed < 0) out_of_memory();
    if (text->length + needed + 1 > text->room) {
        size_t room = text->room ? text->room : 64;
        while (room < text->length + needed + 1) room *= 2;
        text->at = grown(text->at, text->length, room, 1);
        text->room = room;
    }
    vsnprintf(text->at + text->length, needed + 1, format, rest);
    text->length += needed;
}
void add(Text *text, const char *format, ...) { va_list rest; va_start(rest, format); add_list(text, format, rest); va_end(rest); }
char *form(const char *format, ...) {
    Text text = {0};
    va_list rest; va_start(rest, format); add_list(&text, format, rest); va_end(rest);
    return text.at;
}
char *copy(const char *from, size_t length) {
    char *new = take(length + 1);
    memcpy(new, from, length);
    return new;
}
