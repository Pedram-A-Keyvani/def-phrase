/* The runtime of a compiled def-phrase program: values, who frees them, and errors.
 * What words do with values belongs in the libraries. */
#ifndef DL_H
#define DL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DL_UNSET, DL_NOTHING, DL_BOOL, DL_INT, DL_FLOAT, DL_TEXT, DL_LIST, DL_TABLE, DL_RANGE, DL_STREAM, DL_MIXED, DL_PIECE }; /* the last two only for a list's items */

/* A value is two machine words, so it travels in registers. Whatever it points to
 * begins with the count of those who hold it. */
typedef struct dl_text_object *dl_text;
typedef struct dl_list_object *dl_list;
typedef struct dl_table_object *dl_table;
typedef struct dl_span_object *dl_span; /* whole numbers to count through */
typedef struct dl_stream_object *dl_stream; /* texts made as they are read */
typedef struct { uint64_t tag; union { int64_t i; double f; size_t *count; dl_text text; dl_list list; dl_table table; dl_span range; dl_stream stream; } as; } dl_value;
struct dl_text_object { size_t count, length; const char *at; dl_text owner; uint64_t hash; char data[]; }; /* a part points into its owner. A text
 * that grows has no owner and its letters apart from it, in room for dl_room_of(length) bytes,
 * a size_t at its data */
static inline size_t dl_room_of(size_t length) { return length <= 16 ? 16 : (size_t)2 << (63 - __builtin_clzll(length - 1)); }
typedef __typeof__(((dl_value *)0)->as) dl_payload;
/* While every item is of one kind, `kind` is that tag and only the payloads are kept;
 * otherwise `kind` is DL_MIXED and whole values are. A list of texts that are pieces of one
 * text, as `split by` makes, has `kind` DL_PIECE: it keeps that text in `whole` and each item
 * as where it starts in it and how long it is, `from << 32 | length`, with no object for
 * each piece. Something that borrows an item turns it into a list of texts first. */
struct dl_list_object { size_t count, length, room; uint64_t kind; union { dl_payload *same; dl_value *mixed; void *any; } items; dl_text whole; };
enum { DL_INLINE = 4 }; /* a table of up to this many names has no slots: it finds them by reading them all */
/* A table's first name and value are kept in it; from the second on, `keys` and then `values` are
 * one block. `last` is the place of the name found last. */
struct dl_table_object { size_t count; uint32_t length, slot_count; size_t last; dl_text *keys; dl_value *values; uint32_t *slots; dl_text one_key; dl_value one_value; };
struct dl_span_object { size_t count; int64_t first, last; };
/* A stream makes its texts one at a time, from `whole`: `for each` takes each as it comes, and
 * anything else gets them all at once, as a list. The library that makes one says how, and what
 * it keeps in `state` meanwhile. */
struct dl_stream_object { size_t count;
                          bool (*next)(dl_stream s, dl_value *item); /* the next text, the receiver's; false after the last */
                          dl_list (*rest)(dl_stream s);              /* the texts not taken yet, as a list */
                          void (*done)(dl_stream s);                 /* lets go of `state` */
                          dl_text whole; size_t at; void *state; };
typedef struct { const char *file; int line; const char *text; int library; const char *read; } dl_site; /* where an error happened; a library's own line says so; how the line was grouped */

int64_t dl_times(dl_value v, const dl_site *where); /* how many times `repeat` runs */
extern long dl_live; /* objects made and not yet freed */
extern long dl_depth;
extern bool dl_wide; /* a library's own: a number too large to hold is ∞ and no error, while values far out are looked at. What goes wrong ends it */
extern const dl_site *dl_user; /* the line of the program that last called a word of a library */

/* `TRY(PLACE)`: work that may go wrong is run in a function of its own, and an error in it goes back
 * to where it is tried, not out of the program. A function that runs under one keeps what it holds
 * in a frame, `held`, so that the error can let go of it. */
typedef struct dl_frame { struct dl_frame *outer; size_t count; dl_value *held; } dl_frame;
extern dl_frame *dl_frames;
bool dl_tried(void (*work)(const dl_site *where, void **names, void *out), const dl_site *where, void **names, void *out); /* false: it went wrong */
bool dl_is_tried(void); /* an error now would go back to where it is tried */
void dl_apart(void);    /* this is a process of its own now: an error ends it, and says only what went wrong when it was tried */
dl_text dl_reason(void); /* what the last error that was caught said */
_Noreturn void dl_never_set(const dl_site *where, const char *name); /* a mistake in the program, which is never caught */
/* a line under a def's `Proofs:` does not hold: SAID is which, and then what its places are; one with no name is `it` */
__attribute__((cold)) _Noreturn void dl_broken(const dl_site *where, const char *said, int count, const char *const *names, const dl_value *values);
_Noreturn void dl_fail(const dl_site *where, dl_text said); /* an error that says it; takes it over */
_Noreturn void dl_error(const dl_site *where, const char *format, ...) __attribute__((format(printf, 2, 3)));
_Noreturn void dl_unfit(const dl_site *where, const char *phrase, int count, const dl_value *values);
void *dl_allocate(void *old, size_t count, size_t each);
const char *dl_kind(dl_value v);

static inline dl_value dl_unset(void) { return (dl_value){DL_UNSET, {0}}; }
static inline dl_value dl_nothing(void) { return (dl_value){DL_NOTHING, {0}}; }
static inline dl_value dl_bool(bool b) { return (dl_value){DL_BOOL, {.i = b}}; }
static inline dl_value dl_int(int64_t i) { return (dl_value){DL_INT, {.i = i}}; }
static inline dl_value dl_float(double f) { return (dl_value){DL_FLOAT, {.f = f}}; }
static inline dl_value dl_of_text(dl_text t) { return (dl_value){DL_TEXT, {.text = t}}; }
static inline dl_value dl_of_list(dl_list l) { return (dl_value){DL_LIST, {.list = l}}; }
static inline dl_value dl_of_table(dl_table t) { return (dl_value){DL_TABLE, {.table = t}}; }
/* What a word that gives a range gives: its two numbers. A loop keeps them where its other names are, so nothing is allocated for it;
 * they count as held once more than they are, so that letting go of them frees nothing. */
static inline struct dl_span_object dl_range(int64_t first, int64_t last) { return (struct dl_span_object){2, first, last}; }
dl_value dl_of_range(struct dl_span_object range); /* where the kinds are known only when it runs */
/* takes `whole` over. It is written out where it is made, so a loop that takes `next` from it at
 * once knows the function, and the C compiler can write that out in the loop. */
static inline __attribute__((always_inline)) dl_value dl_stream_new(dl_text whole, bool (*next)(dl_stream, dl_value *), dl_list (*rest)(dl_stream), void (*done)(dl_stream)) {
    dl_stream s = dl_allocate(NULL, 1, sizeof *s);
    *s = (struct dl_stream_object){1, next, rest, done, whole, 0, NULL};
    dl_live++;
    return (dl_value){DL_STREAM, {.stream = s}};
}

void dl_free(dl_value v);
static inline dl_value dl_keep(dl_value v) { if (v.tag >= DL_TEXT) ++*v.as.count; return v; }
static inline void dl_drop(dl_value v) { if (v.tag >= DL_TEXT && !--*v.as.count) dl_free(v); }
/* the kind of every item of a list of one kind (a list of pieces is a list of texts); 0 for another list or another value */
static inline uint64_t dl_items(dl_value v) {
    if (v.tag != DL_LIST) return 0;
    uint64_t kind = v.as.list->kind;
    return kind == DL_PIECE ? DL_TEXT : kind == DL_INT || kind == DL_FLOAT || kind == DL_TEXT || kind == DL_BOOL ? kind : 0;
}
/* where the compiler worked out a kind: a mistake there cannot go unnoticed */
static inline dl_value dl_sure(dl_value v, int tag) {
    if (__builtin_expect(v.tag != (uint64_t)tag, 0)) dl_error(NULL, "the compiler mistook a kind");
    return v;
}
static inline void dl_need(dl_value v, const dl_site *where, const char *name) { if (__builtin_expect(v.tag == DL_UNSET, 0)) dl_error(where, "%s is not set yet", name); }

/* ---- texts */
dl_text dl_text_new(const char *data, size_t length); /* a new reference */
dl_text dl_text_part(dl_text of, size_t from, size_t length);
dl_value dl_fixed(const char *data, size_t length);   /* a text written in the program */
dl_text dl_shown_made(dl_value v);                    /* dl_shown of what is not a text */
static inline dl_text dl_shown(dl_value v) {           /* as `say` prints it; a new reference */
    if (v.tag == DL_TEXT) { ++v.as.text->count; return v.as.text; }
    return dl_shown_made(v);
}

/* ---- lists */
dl_list dl_list_new(void);
void dl_list_make_room(dl_list l, uint64_t tag); /* for one more item of that tag */
void dl_list_unpiece(dl_list l);                 /* each piece becomes a text of its own */
static inline void dl_list_add(dl_list l, dl_value item) { /* takes the item over */
    if (__builtin_expect(l->length == l->room || (l->kind != item.tag && l->kind != DL_MIXED), 0)) dl_list_make_room(l, item.tag);
    if (l->kind == DL_MIXED) l->items.mixed[l->length++] = item; else l->items.same[l->length++] = item.as;
}
/* adds the piece of OF from FROM, LENGTH bytes long: as a place in the text, while every item is */
void dl_list_add_piece(dl_list l, dl_text of, size_t from, size_t length);
static inline dl_value dl_list_at(dl_list l, size_t n) { /* borrowed; n is below the length */
    if (__builtin_expect(l->kind == DL_PIECE, 0)) dl_list_unpiece(l); /* something borrowed must exist */
    return l->kind == DL_MIXED ? l->items.mixed[n] : (dl_value){l->kind, l->items.same[n]};
}
/* the item, the caller's own: a piece is made only now */
static inline dl_value dl_list_get(dl_list l, size_t n) {
    if (__builtin_expect(l->kind >= DL_MIXED, 0)) { /* DL_MIXED or DL_PIECE, the last two */
        if (l->kind == DL_MIXED) return dl_keep(l->items.mixed[n]);
        uint64_t p = (uint64_t)l->items.same[n].i;
        return dl_of_text(dl_text_part(l->whole, p >> 32, p & 0xFFFFFFFFu));
    }
    return dl_keep((dl_value){l->kind, l->items.same[n]});
}
void dl_replace(dl_value list, size_t n, dl_value item); /* where `list` is a list */

/* ---- tables keep the order names were put in */
dl_table dl_table_new(void);
const dl_value *dl_table_look(dl_table t, dl_text name);
void dl_table_put(dl_table t, dl_text name, dl_value value);
/* the name found last is mostly asked for again, or set next */
static inline const dl_value *dl_table_find(dl_table t, dl_text name) { return t->keys[t->last] == name ? &t->values[t->last] : dl_table_look(t, name); }
/* The last step of a hash: H, made of the length and what came before, and the last up to 8 bytes as one number, the first in its
 * lowest bits. It is never 0: a text with 0 has none yet. Each step can be undone, in the 63 bits that are kept, so two texts of one
 * length up to 7 bytes never have the same. */
#define DL_MUCH UINT64_C(0x9E3779B97F4A7C15)
static inline uint64_t dl_mixed(uint64_t h, uint64_t last) { return h = (h ^ last) * DL_MUCH << 1 >> 1, (h ^ h >> 32) | UINT64_C(1) << 63; }
/* The name of a table that has these bytes of a text, put there with nothing when it has none: so equal parts are one text. It is the
 * table's: keep it. A short one is read at once, and its hash alone says whether it is there. */
dl_text dl_table_name_look(dl_table t, dl_text of, size_t from, size_t length);
static inline dl_text dl_table_name(dl_table t, dl_text of, size_t from, size_t length) {
    if (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && length < 8 && from + 8 <= of->length && t->slot_count) {
        uint64_t v;
        memcpy(&v, of->at + from, 8);
        uint64_t h = dl_mixed(length * DL_MUCH, v & ((UINT64_C(1) << 8 * length) - 1));
        for (size_t i = h & (t->slot_count - 1); t->slots[i]; i = (i + 1) & (t->slot_count - 1)) {
            dl_text key = t->keys[t->slots[i] - 1];
            if (key->hash == h && key->length == length) return key;
        }
    }
    return dl_table_name_look(t, of, from, length);
}
static inline void dl_table_set(dl_table t, dl_text name, dl_value value) { /* takes the value over */
    if (t->keys[t->last] != name) { dl_table_put(t, name, value); return; }
    dl_value old = t->values[t->last];
    t->values[t->last] = value;
    dl_drop(old);
}

/* ---- what compiled lines use */
dl_value dl_copied(dl_value v); /* takes v over */
/* what a name keeps: a list or table of its own; takes v over */
static inline dl_value dl_kept(dl_value v) { return v.tag >= DL_LIST ? dl_copied(v) : v; }
static inline dl_value dl_listed(dl_value v) { return v.tag >= DL_RANGE ? dl_copied(v) : v; } /* a range or stream becomes a list */
static inline bool dl_truth(dl_value v) {
    switch (v.tag) {
    case DL_BOOL: case DL_INT: return v.as.i != 0;
    case DL_FLOAT: return v.as.f != 0;
    case DL_TEXT: return v.as.text->length != 0;
    case DL_LIST: return v.as.list->length != 0;
    case DL_TABLE: return v.as.table->length != 0;
    case DL_RANGE: case DL_STREAM: return true;
    default: return false;
    }
}
bool dl_next_other(dl_value items, size_t *at, size_t *size, dl_value *item, const dl_site *where);
/* the next item of what is gone through; `item` is the receiver's */
static inline bool dl_next(dl_value items, size_t *at, size_t *size, dl_value *item, const dl_site *where) {
    if (items.tag == DL_LIST) { /* it may grow meanwhile */
        if (*at >= items.as.list->length) return false;
        *item = dl_list_get(items.as.list, (*at)++);
        return true;
    }
    if (items.tag == DL_RANGE) {
        int64_t first = items.as.range->first, last = items.as.range->last;
        uint64_t steps = last >= first ? (uint64_t)last - first : (uint64_t)first - last;
        if (*at > steps) return false;
        *item = dl_int(last >= first ? first + (int64_t)*at : first - (int64_t)*at);
        ++*at;
        return true;
    }
    return dl_next_other(items, at, size, item, where);
}
static inline void dl_enter(const dl_site *where) { if (__builtin_expect(++dl_depth > 100000, 0)) dl_error(where, "the word calls itself without end"); }
static inline void dl_leave(void) { dl_depth--; }
static inline void dl_answer(dl_value *result, dl_value v) { if (v.tag > DL_NOTHING) { dl_drop(*result); *result = v; } }
void dl_print(dl_value v);  /* a line of its own */
void dl_result(dl_value v); /* a line of the program had a value */
int dl_run(void (*program)(void));
#endif
