#define _GNU_SOURCE
#include "dl.h"
#include <math.h>
#include <pthread.h>
#include <setjmp.h>
#include <stdarg.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/mman.h> /* for huge pages, which make a program faster; it is the same without them */
#endif
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <locale.h>
__declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned);
#endif

long dl_live, dl_depth;
const dl_site *dl_user;

static void flush(void) { if (fflush(stdout)) _exit(1); }
static bool unfit; /* a word was given what it does not take: how the line was grouped may be why */
#ifdef _WIN32
/* With no frame, `longjmp` goes straight back. With one it walks through each function on the way, and is lost in one that ends
 * with a call that never comes back */
#ifdef __x86_64__
#define MARK_BACK(back) _setjmp(back, NULL)
#else
#define MARK_BACK setjmp
#endif
#define GO_BACK longjmp
#else /* the plain ones may save the signals too, which is slow */
#define MARK_BACK _setjmp
#define GO_BACK _longjmp
#endif
typedef struct dl_trial { jmp_buf back; struct dl_trial *outer; dl_frame *frames; const dl_site *user; long depth; } dl_trial;
static dl_trial *trial; /* the inner one */
dl_frame *dl_frames;
static dl_text reason;       /* what the last error that was caught said */
static bool only_why;        /* a part in parallel says only why: the program says the rest */
bool dl_is_tried(void) { return trial; }
void dl_apart(void) { only_why = trial, trial = NULL; }
dl_text dl_reason(void) { return reason ? dl_keep(dl_of_text(reason)).as.text : dl_text_new("", 0); }
bool dl_tried(void (*work)(const dl_site *, void **, void *), const dl_site *where, void **names, void *out) {
    dl_trial this = {.outer = trial, .frames = dl_frames, .user = dl_user, .depth = dl_depth};
    if (MARK_BACK(this.back)) return false;
    trial = &this;
    work(where, names, out);
    trial = this.outer;
    return true;
}
/* back to where it is tried, once what the functions in between hold is let go of */
__attribute__((cold)) static _Noreturn void caught(dl_text made) {
    if (reason) dl_drop(dl_of_text(reason));
    reason = made;
    dl_trial *to = trial;
    for (dl_frame *f = dl_frames; f != to->frames; f = f->outer)
        for (size_t i = f->count; i-- > 0;) dl_drop(f->held[i]);
    trial = to->outer, dl_frames = to->frames, dl_user = to->user, dl_depth = to->depth;
    GO_BACK(to->back, 1);
}
_Noreturn void dl_never_set(const dl_site *where, const char *name) { trial = NULL; dl_error(where, "%s is not set yet", name); }
_Noreturn void dl_error(const dl_site *where, const char *format, ...) {
    if (trial && where) {
        va_list said; va_start(said, format);
        int length = vsnprintf(NULL, 0, format, said);
        va_end(said), va_start(said, format);
        char *made = dl_allocate(NULL, (size_t)length + 1, 1);
        vsnprintf(made, (size_t)length + 1, format, said);
        va_end(said);
        dl_text text = dl_text_new(made, (size_t)length);
        free(made), unfit = false;
        caught(text);
    }
    flush();
    /* a fault in a library's line is the fault of the line of the program that called it */
    if (where && where->library && dl_user) where = dl_user;
    if (only_why) where = NULL;
    if (where) fprintf(stderr, "%s, line %d: ", where->file, where->line);
    va_list rest; va_start(rest, format); vfprintf(stderr, format, rest); va_end(rest);
    if (where) fprintf(stderr, "\n    %s", where->text);
    if (unfit && where && where->read) fprintf(stderr, "\n    read as: %s", where->read);
    if (!only_why) fputc('\n', stderr);
    _exit(1); /* what is still held is the system's to take back */
}
_Noreturn void dl_fail(const dl_site *where, dl_text said) {
    if (trial && where) caught(said);
    dl_error(where, "%.*s", (int)said->length, said->at);
}
const char *dl_kind(dl_value v) {
    static const char *kinds[] = {"nothing", "nothing", "a truth", "a whole number", "a number", "a text", "a list", "a table", "a list", "a list"};
    return kinds[v.tag];
}
_Noreturn void dl_unfit(const dl_site *where, const char *phrase, int count, const dl_value *values) {
    char given[200] = "nothing";
    for (int i = 0, used = 0; i < count && used < 150; i++)
        used += snprintf(given + used, sizeof given - used, "%s%s", i ? " and " : "", dl_kind(values[i]));
    unfit = true;
    dl_error(where, "`%s` does not take %s", phrase, given);
}
void *dl_allocate(void *old, size_t count, size_t each) {
    size_t size;
    void *p = __builtin_mul_overflow(count, each, &size) ? NULL : realloc(old, size ? size : 1);
    if (!p) dl_error(NULL, "out of memory");
    return p;
}

/* ---- texts */
dl_text dl_text_new(const char *data, size_t length) {
    if (length > SIZE_MAX / 2) dl_error(NULL, "out of memory");
    dl_text t = dl_allocate(NULL, sizeof *t + length, 1);
    *t = (struct dl_text_object){1, length, t->data, NULL};
    dl_live++;
    if (length) memcpy(t->data, data, length);
    return t;
}
/* Parts are all one small size and come in great numbers, so they are cut from blocks
 * and handed out again. Memory checkers should see each one, so under them they are not.
 * (A program has one thread.) */
#ifdef __SANITIZE_ADDRESS__
static dl_text part_new(void) { return dl_allocate(NULL, sizeof(struct dl_text_object), 1); }
static void part_free(dl_text t) { free(t); }
#else
static dl_text spare; /* chained through `owner` */
static dl_text part_new(void) {
    if (!spare) {
        enum { DL_PARTS = 2 << 20, DL_MANY = DL_PARTS / sizeof(struct dl_text_object) }; /* one huge page, where there are some: they make the splitting faster */
        char *room = dl_allocate(NULL, 2, DL_PARTS); /* what is before and after the page is never touched */
        struct dl_text_object *block = (void *)(room + (DL_PARTS - (uintptr_t)room % DL_PARTS) % DL_PARTS);
#ifdef MADV_HUGEPAGE
        madvise(block, DL_PARTS, MADV_HUGEPAGE);
#endif
        for (int i = 0; i < DL_MANY; i++) block[i].owner = spare, spare = &block[i];
    }
    dl_text t = spare;
    spare = t->owner;
    return t;
}
static void part_free(dl_text t) { t->owner = spare, spare = t; }
#endif
dl_text dl_text_part(dl_text of, size_t from, size_t length) {
    dl_text t = part_new();
    *t = (struct dl_text_object){1, length, of->at + from, of->owner ? of->owner : of};
    t->owner->count++;
    dl_live++;
    return t;
}
dl_value dl_fixed(const char *data, size_t length) { /* the program holds it to the end */
    dl_text t = dl_text_new(data, length);
    dl_live--;
    return dl_of_text(t);
}
/* Tables, and the small blocks of their names, are a few sizes and can come in great numbers, as
 * the rows of a list: they have their own spares, cut from blocks. (Lists and ranges are few: in a pool, the loops that fill them ran
 * slower.) Under memory checkers each is its own allocation. */
typedef struct { size_t size; void *spare; /* chained through each one's first bytes */ } dl_pool;
#ifdef __SANITIZE_ADDRESS__
static void *pool_take(dl_pool *pool) { return dl_allocate(NULL, 1, pool->size); }
static void pool_give(dl_pool *pool, void *object) { (void)pool; free(object); }
#else
__attribute__((noinline)) static void pool_grow(dl_pool *pool) {
    enum { DL_BLOCK = 256 << 10 };
    size_t many = DL_BLOCK / pool->size;
    char *block = dl_allocate(NULL, many, pool->size);
    for (size_t i = many; i-- > 0;) *(void **)(block + i * pool->size) = pool->spare, pool->spare = block + i * pool->size;
}
static void *pool_take(dl_pool *pool) {
    if (__builtin_expect(!pool->spare, 0)) pool_grow(pool);
    void *object = pool->spare;
    pool->spare = *(void **)object;
    return object;
}
static void pool_give(dl_pool *pool, void *object) { *(void **)object = pool->spare, pool->spare = object; }
#endif
static dl_pool tables = {sizeof(struct dl_table_object), NULL};

dl_value dl_of_range(struct dl_span_object range) {
    dl_span s = dl_allocate(NULL, 1, sizeof *s);
    *s = range, s->count = 1;
    dl_live++;
    return (dl_value){DL_RANGE, {.range = s}};
}

/* ---- lists */
dl_list dl_list_new(void) {
    dl_list l = dl_allocate(NULL, 1, sizeof *l);
    *l = (struct dl_list_object){.count = 1, .kind = DL_UNSET};
    dl_live++;
    return l;
}
/* A list of many items is one great buffer. Past a few megabytes it is mapped on its own,
 * so growing it moves no bytes and the system can back it with huge pages. */
#if defined(MADV_HUGEPAGE) && defined(MREMAP_MAYMOVE) && !defined(__SANITIZE_ADDRESS__)
enum { DL_MAPPED = 4 << 20, DL_HUGE_PAGE = 2 << 20 }; /* DL_: Android's math.h has a HUGE */
static size_t whole_pages(size_t n) { return (n + DL_HUGE_PAGE - 1) & ~(size_t)(DL_HUGE_PAGE - 1); }
static void *dl_buffer_grow(void *old, size_t was, size_t now) {
    if (now < DL_MAPPED) return dl_allocate(old, now, 1);
    void *p;
    if (was >= DL_MAPPED) p = mremap(old, whole_pages(was), whole_pages(now), MREMAP_MAYMOVE);
    else {
        p = mmap(NULL, whole_pages(now), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p != MAP_FAILED) {
            if (was) memcpy(p, old, was);
            free(old);
        }
    }
    if (p == MAP_FAILED) dl_error(NULL, "out of memory");
    madvise(p, whole_pages(now), MADV_HUGEPAGE);
    return p;
}
static void dl_buffer_free(void *p, size_t bytes) {
    if (bytes >= DL_MAPPED) munmap(p, whole_pages(bytes)); else free(p);
}
#else
static void *dl_buffer_grow(void *old, size_t was, size_t now) { return dl_allocate(old, now, 1); }
static void dl_buffer_free(void *p, size_t bytes) { free(p); }
#endif
void dl_list_unpiece(dl_list l) {
    dl_text whole = l->whole;
    if (l->kind != DL_PIECE) return;
    l->whole = NULL, l->kind = DL_TEXT;
    for (size_t i = 0; i < l->length; i++) {
        uint64_t p = (uint64_t)l->items.same[i].i;
        l->items.same[i].text = dl_text_part(whole, p >> 32, p & 0xFFFFFFFFu);
    }
    dl_drop(dl_of_text(whole));
}
void dl_list_add_piece(dl_list l, dl_text of, size_t from, size_t length) {
    dl_text whole = of->owner ? of->owner : of;
    size_t at = (size_t)(of->at - whole->at) + from;
    if (!l->length && l->kind == DL_UNSET && whole->length <= 0xFFFFFFFFu) {
        l->whole = whole, l->kind = DL_PIECE;
        whole->count++;
    }
    if (l->kind != DL_PIECE || l->whole != whole) { dl_list_add(l, dl_of_text(dl_text_part(of, from, length))); return; }
    if (l->length == l->room) {
        size_t was = l->room * sizeof(dl_payload);
        l->room = l->room ? l->room * 2 : 8;
        l->items.any = dl_buffer_grow(l->items.any, was, l->room * sizeof(dl_payload));
    }
    l->items.same[l->length++].i = (int64_t)((uint64_t)at << 32 | length);
}
void dl_list_make_room(dl_list l, uint64_t tag) {
    dl_list_unpiece(l);
    if (l->kind == DL_UNSET) l->kind = tag;
    if (l->kind != tag && l->kind != DL_MIXED) { /* from now on, whole values */
        size_t room = l->room ? l->room : 8;
        dl_value *mixed = dl_buffer_grow(NULL, 0, room * sizeof *mixed);
        for (size_t i = 0; i < l->length; i++) mixed[i] = dl_list_at(l, i);
        dl_buffer_free(l->items.any, l->room * sizeof(dl_payload));
        l->items.mixed = mixed, l->kind = DL_MIXED, l->room = room;
    }
    if (l->length == l->room) {
        size_t each = l->kind == DL_MIXED ? sizeof(dl_value) : sizeof(dl_payload), was = l->room * each;
        l->room = l->room ? l->room * 2 : 8;
        l->items.any = dl_buffer_grow(l->items.any, was, l->room * each);
    }
}
void dl_replace(dl_value list, size_t n, dl_value item) {
    if (list.tag != DL_LIST || n >= list.as.list->length) return;
    dl_list l = list.as.list;
    dl_value old = dl_list_at(l, n);
    item = dl_kept(dl_keep(item));
    if (l->kind != item.tag && l->kind != DL_MIXED) dl_list_make_room(l, item.tag);
    if (l->kind == DL_MIXED) l->items.mixed[n] = item; else l->items.same[n] = item.as;
    dl_drop(old);
}

/* ---- tables */
/* The hash of some bytes, 8 at a time; the last up to 8 are read as two halves that may lie over each other. It is never 0: a text
 * with 0 has none yet. Its low bits say where a table looks first. */
static inline uint64_t hash_of(const char *s, size_t length) {
    const uint64_t much = UINT64_C(0x9E3779B97F4A7C15);
    uint64_t h = length * much, v = 0;
    for (; length > 8; s += 8, length -= 8) memcpy(&v, s, 8), h = (h ^ v) * much, h ^= h >> 29;
    if (length >= 4) {
        uint32_t a, b;
        memcpy(&a, s, 4), memcpy(&b, s + length - 4, 4);
        v = a | (uint64_t)b << 32;
    } else v = length ? (unsigned char)s[0] | (uint64_t)(unsigned char)s[length / 2] << 8 | (uint64_t)(unsigned char)s[length - 1] << 16 : 0;
    h = (h ^ v) * much;
    return (h ^ h >> 32) | UINT64_C(1) << 63;
}
static inline bool same_bytes(const char *a, const char *b, size_t length) { /* up to 8 without a call */
    if (length > 8 || length < 4) return length > 8 ? !memcmp(a, b, length) : !length || (a[0] == b[0] && a[length / 2] == b[length / 2] && a[length - 1] == b[length - 1]);
    uint32_t v, w, x, y;
    memcpy(&v, a, 4), memcpy(&w, b, 4), memcpy(&x, a + length - 4, 4), memcpy(&y, b + length - 4, 4);
    return !((v ^ w) | (x ^ y));
}
__attribute__((noinline)) static uint64_t hash_made(dl_text t) { return t->hash = hash_of(t->at, t->length); }
static inline uint64_t hash(dl_text t) { return t->hash ? t->hash : hash_made(t); } /* kept in the text: a word met again is not read again */
/* A table has room for 1 name in itself, as each row of a list often needs; then its names, and
 * then their values, are one block, of room for 4, then twice as many each time. So the room
 * follows from the length, and is full at 1, 4, 8, 16 and so on. */
static size_t room_of(size_t length) { return length <= 1 ? 1 : length <= 4 ? 4 : (size_t)1 << (64 - __builtin_clzll(length - 1)); }
static bool full(dl_table t) { return t->length == 1 || (t->length >= 4 && !(t->length & (t->length - 1))); }
static dl_pool rooms_of_4 = {4 * (sizeof(dl_text) + sizeof(dl_value)), NULL};
static void block_give(dl_text *block, size_t room) {
    if (room == 4) pool_give(&rooms_of_4, block);
    else if (room > 4) free(block);
}
__attribute__((noinline)) static void grow(dl_table t) { /* a full one */
    size_t room = t->length == 1 ? 4 : (size_t)t->length * 2;
    dl_text *keys = room == 4 ? pool_take(&rooms_of_4) : dl_allocate(NULL, room, sizeof(dl_text) + sizeof(dl_value));
    dl_value *values = (dl_value *)(keys + room);
    memcpy(keys, t->keys, t->length * sizeof *keys), memcpy(values, t->values, t->length * sizeof *values);
    block_give(t->keys, room_of(t->length));
    t->keys = keys, t->values = values;
}
dl_table dl_table_new(void) {
    dl_table t = pool_take(&tables);
    *t = (struct dl_table_object){.count = 1}; /* its key in itself is NULL, where `again` finds nothing */
    t->keys = &t->one_key, t->values = &t->one_value;
    dl_live++;
    return t;
}
/* where `name` is, or the empty slot it would take, from slot i on; a slot holds a place + 1 */
__attribute__((noinline)) static size_t search(dl_table t, dl_text name, uint64_t h, size_t i) {
    for (;;) {
        uint32_t n = t->slots[i];
        if (!n) return i;
        dl_text key = t->keys[n - 1]; /* a key in a table has its hash kept, so another key is mostly told apart by it */
        if (key == name || (key->hash == h && key->length == name->length && same_bytes(key->at, name->at, name->length))) return i;
        i = (i + 1) & (t->slot_count - 1);
    }
}
/* Most often the name is the very text that is there, in the first slot it could take: that is
 * found without a search. */
static inline size_t slot(dl_table t, dl_text name) {
    uint64_t h = hash(name);
    size_t i = h & (t->slot_count - 1);
    uint32_t n = t->slots[i];
    if (n && t->keys[n - 1] == name) return i;
    return search(t, name, h, i);
}
/* A name is often looked at and then set (`has`, `at`, `put`): the one found last needs no search.
 * A table never loses a name, so `last` is always one of its places, or 0 in an empty table, whose
 * first key is NULL. */
static bool again(dl_table t, dl_text name) { return t->keys[t->last] == name; }
/* A table of a few names has no slots: it reads them all. Its finding and setting are out of the
 * way of a table with slots, whose are inlined where they are used. */
static size_t read_all(dl_table t, dl_text name) { /* where `name` is, or the length */
    for (size_t i = 0; i < t->length; i++) {
        dl_text key = t->keys[i];
        if (key == name || (key->length == name->length && hash(key) == hash(name) && same_bytes(key->at, name->at, name->length))) return i;
    }
    return t->length;
}
__attribute__((noinline)) static const dl_value *find_inside(dl_table t, dl_text name) {
    size_t i = read_all(t, name);
    if (i == t->length) return NULL;
    t->last = i;
    return &t->values[i];
}
__attribute__((noinline)) static bool set_inside(dl_table t, dl_text name, dl_value value) { /* false: it needs slots */
    size_t i = read_all(t, name);
    if (i < t->length) {
        dl_value old = t->values[i];
        t->values[i] = value;
        dl_drop(old);
        return true;
    }
    if (t->length == DL_INLINE) return false;
    if (full(t)) grow(t);
    dl_keep(dl_of_text(name));
    t->keys[t->length] = name;
    t->values[t->length++] = value;
    return true;
}
const dl_value *dl_table_find(dl_table t, dl_text name) {
    if (again(t, name)) return &t->values[t->last];
    if (!t->slot_count) return find_inside(t, name);
    uint32_t n = t->slots[slot(t, name)];
    if (!n) return NULL;
    t->last = n - 1;
    return &t->values[t->last];
}
/* the name of the table that has these bytes of a text, put there with nothing when it has none: so equal parts are one text */
dl_text dl_table_name(dl_table t, dl_text of, size_t from, size_t length) {
    const char *at = of->at + from;
    if (t->slot_count) {
        uint64_t h = hash_of(at, length);
        for (size_t i = h & (t->slot_count - 1); t->slots[i]; i = (i + 1) & (t->slot_count - 1)) {
            dl_text key = t->keys[t->slots[i] - 1];
            if (key->hash == h && key->length == length && same_bytes(key->at, at, length)) return key;
        }
    }
    dl_text part = dl_text_part(of, from, length);
    if (!t->slot_count && t->length) {
        size_t i = read_all(t, part);
        if (i < t->length) return dl_drop(dl_of_text(part)), t->keys[i];
    }
    dl_table_set(t, part, dl_nothing());
    dl_drop(dl_of_text(part)); /* the table has it */
    return part;
}
__attribute__((noinline)) static void set_other(dl_table t, dl_text name, dl_value value);
void dl_table_set(dl_table t, dl_text name, dl_value value) {
    if (again(t, name)) {
        dl_value old = t->values[t->last];
        t->values[t->last] = value;
        dl_drop(old);
        return;
    }
    set_other(t, name, value);
}
/* setting a name other than the one found last */
static void set_other(dl_table t, dl_text name, dl_value value) {
    if (!t->slot_count && set_inside(t, name, value)) return;
    if (t->length + 1 >= t->slot_count / 4) { /* a quarter full at most: a name is mostly in the first slot it could take */
        if (t->length >= UINT32_MAX / 4) dl_error(NULL, "out of memory");
        t->slot_count = t->slot_count ? t->slot_count * 2 : 32;
        free(t->slots);
        t->slots = dl_allocate(NULL, t->slot_count, sizeof *t->slots);
        memset(t->slots, 0, t->slot_count * sizeof *t->slots);
        for (size_t n = 0; n < t->length; n++) t->slots[slot(t, t->keys[n])] = n + 1;
    }
    size_t i = slot(t, name);
    uint32_t n = t->slots[i];
    if (n) {
        dl_value old = t->values[n - 1];
        t->values[n - 1] = value;
        dl_drop(old);
        return;
    }
    if (full(t)) grow(t);
    dl_keep(dl_of_text(name));
    t->keys[t->length] = name;
    t->values[t->length] = value;
    t->slots[i] = ++t->length;
}

__attribute__((noinline, cold)) static void free_letters(dl_text t) { free((char *)t->at); } /* of a text that grows */
void dl_free(dl_value v) {
    dl_live--;
    if (v.tag == DL_TEXT) {
        dl_text owner = v.as.text->owner;
        if (!owner) {
            if (__builtin_expect(v.as.text->at != v.as.text->data, 0)) free_letters(v.as.text);
            free(v.as.text);
        } else {
            part_free(v.as.text);
            dl_drop(dl_of_text(owner));
        }
    } else if (v.tag == DL_RANGE) free(v.as.range);
    else if (v.tag == DL_STREAM) {
        if (v.as.stream->done) v.as.stream->done(v.as.stream);
        dl_drop(dl_of_text(v.as.stream->whole));
        free(v.as.stream);
    } else if (v.tag == DL_LIST) {
        dl_list l = v.as.list;
        if (l->kind == DL_PIECE) dl_drop(dl_of_text(l->whole));
        else if (l->kind == DL_MIXED) for (size_t i = 0; i < l->length; i++) dl_drop(l->items.mixed[i]);
        else if (l->kind >= DL_TEXT) for (size_t i = 0; i < l->length; i++) dl_drop((dl_value){l->kind, l->items.same[i]});
        /* numbers, truths and nothing hold nothing to let go of */
        dl_buffer_free(v.as.list->items.any, v.as.list->room * (v.as.list->kind == DL_MIXED ? sizeof(dl_value) : sizeof(dl_payload)));
        free(v.as.list);
    } else {
        dl_table t = v.as.table;
        for (size_t i = 0; i < t->length; i++) { dl_drop(dl_of_text(t->keys[i])); dl_drop(t->values[i]); }
        block_give(t->keys, room_of(t->length));
        free(t->slots);
        pool_give(&tables, t);
    }
}
dl_value dl_copied(dl_value v) {
    if (v.tag == DL_TABLE && v.as.table->count == 1 && !v.as.table->length) return v; /* a new table, first */
    if (v.tag == DL_STREAM) {
        dl_list list = v.as.stream->rest(v.as.stream);
        dl_drop(v);
        return dl_of_list(list);
    }
    if (v.tag == DL_RANGE) {
        dl_list list = dl_list_new();
        dl_value item;
        for (size_t at = 0, size = 0; dl_next(v, &at, &size, &item, NULL);) dl_list_add(list, item);
        dl_drop(v);
        return dl_of_list(list);
    }
    if (v.tag == DL_LIST) {
        uint64_t kind = v.as.list->kind;
        if (v.as.list->count == 1 && kind != DL_LIST && kind != DL_TABLE && kind != DL_RANGE && kind != DL_STREAM && kind != DL_MIXED) return v; /* nobody else holds it, or anything in it */
        dl_list list = dl_list_new();
        if (kind == DL_PIECE) { /* the same places in the same text */
            for (size_t i = 0; i < v.as.list->length; i++) {
                uint64_t p = (uint64_t)v.as.list->items.same[i].i;
                dl_list_add_piece(list, v.as.list->whole, p >> 32, p & 0xFFFFFFFFu);
            }
            dl_drop(v);
            return dl_of_list(list);
        }
        for (size_t i = 0; i < v.as.list->length; i++) dl_list_add(list, dl_kept(dl_keep(dl_list_at(v.as.list, i))));
        dl_drop(v);
        return dl_of_list(list);
    }
    if (v.tag == DL_TABLE) {
        if (v.as.table->count == 1) { /* nobody else holds it: it is its own, unless it holds a list or table */
            size_t i = 0;
            while (i < v.as.table->length && v.as.table->values[i].tag < DL_LIST) i++;
            if (i == v.as.table->length) return v;
        }
        dl_table table = dl_table_new();
        for (size_t i = 0; i < v.as.table->length; i++) dl_table_set(table, v.as.table->keys[i], dl_kept(dl_keep(v.as.table->values[i])));
        dl_drop(v);
        return dl_of_table(table);
    }
    return v;
}
bool dl_next_other(dl_value items, size_t *at, size_t *size, dl_value *item, const dl_site *where) {
    size_t n = *at;
    if (items.tag == DL_TEXT) { /* letter by letter */
        if (n >= items.as.text->length) return false;
        size_t end = n + 1;
        while (end < items.as.text->length && ((unsigned char)items.as.text->at[end] & 0xC0) == 0x80) end++;
        *item = dl_of_text(dl_text_new(items.as.text->at + n, end - n));
        *at = end;
    } else if (items.tag == DL_TABLE) { /* name by name */
        if (!n) *size = items.as.table->length;
        else if (items.as.table->length != *size) dl_error(where, "the table gained a name while being gone through");
        if (n >= items.as.table->length) return false;
        *item = dl_keep(dl_of_text(items.as.table->keys[n]));
        *at = n + 1;
    } else if (items.tag == DL_STREAM) return items.as.stream->next(items.as.stream, item);
    else dl_error(where, "cannot go through %s", dl_kind(items));
    return true;
}

/* ---- printing */
#define DL_NUMBER_ROOM 40
/* writes the shortest digits that read back the same into s; gives their length */
static size_t number_text(char s[DL_NUMBER_ROOM], double f) {
    if (isfinite(f) && f == trunc(f) && fabs(f) < 1e16) return (size_t)snprintf(s, DL_NUMBER_ROOM, "%.0f", f == 0 ? 0.0 : f);
    int length = 0;
    for (int digits = 1; digits <= 17; digits++) {
        length = snprintf(s, DL_NUMBER_ROOM, "%.*g", digits, f);
        if (strtod(s, NULL) == f) break;
    }
    return (size_t)length;
}
/* where a value is written: a text that grows, or the room before a file, which gets it when that is full */
typedef struct { FILE *file; char *data; size_t length, room; } dl_out;
__attribute__((noinline)) static void more_room(dl_out *out, size_t length) {
    if (!out->file) out->data = dl_allocate(out->data, out->room = (out->length + length) * 2 + 64, 1);
    else fwrite(out->data, 1, out->length, out->file), out->length = 0;
}
static inline void put(dl_out *out, const char *data, size_t length) {
    if (length > out->room - out->length) more_room(out, length);
    if (length > out->room) { fwrite(data, 1, length, out->file); return; }
    if (length) memcpy(out->data + out->length, data, length);
    out->length += length;
}
#define PUT(out, text) put(out, text, sizeof text - 1)
static size_t whole_text(char s[DL_NUMBER_ROOM], int64_t i) { return (size_t)snprintf(s, DL_NUMBER_ROOM, "%lld", (long long)i); }
static void write_value(dl_out *out, dl_value v, bool inside) {
    char number[DL_NUMBER_ROOM];
    switch (v.tag) {
    case DL_BOOL: if (v.as.i) PUT(out, "True"); else PUT(out, "False"); break;
    case DL_INT: put(out, number, whole_text(number, v.as.i)); break;
    case DL_FLOAT: put(out, number, number_text(number, v.as.f)); break;
    case DL_TEXT:
        if (inside) PUT(out, "\"");
        put(out, v.as.text->at, v.as.text->length);
        if (inside) PUT(out, "\"");
        break;
    case DL_LIST:
        PUT(out, "[");
        for (size_t i = 0; i < v.as.list->length; i++) { if (i) PUT(out, ", "); write_value(out, dl_list_at(v.as.list, i), true); }
        PUT(out, "]");
        break;
    case DL_TABLE:
        PUT(out, "{");
        for (size_t i = 0; i < v.as.table->length; i++) {
            if (i) PUT(out, ", ");
            write_value(out, dl_of_text(v.as.table->keys[i]), true);
            PUT(out, ": ");
            write_value(out, v.as.table->values[i], true);
        }
        PUT(out, "}");
        break;
    default: if (inside) PUT(out, "nothing");
    }
}
dl_text dl_shown_made(dl_value v) {
    if (v.tag == DL_INT || v.tag == DL_FLOAT) {
        char s[DL_NUMBER_ROOM];
        return dl_text_new(s, v.tag == DL_INT ? whole_text(s, v.as.i) : number_text(s, v.as.f));
    }
    dl_out out = {0};
    write_value(&out, v, false);
    dl_text t = dl_text_new(out.data, out.length);
    free(out.data);
    return t;
}
void dl_print(dl_value v) {
    if (v.tag == DL_TEXT) fwrite(v.as.text->at, 1, v.as.text->length, stdout);
    else {
        char room[1024];
        dl_out out = {stdout, room, 0, sizeof room};
        write_value(&out, v, false);
        fwrite(room, 1, out.length, stdout);
    }
    if (putchar('\n') == EOF) exit(1);
}
void dl_result(dl_value v) { if (v.tag > DL_NOTHING) dl_print(v); }

static void *thread(void *program) { ((void (*)(void))program)(); return NULL; }
int dl_run(void (*program)(void)) {
#ifdef _WIN32 /* what is read and said is the same bytes as on any system, and names and letters are UTF-8 */
    _setmode(0, _O_BINARY), _setmode(1, _O_BINARY), _setmode(2, _O_BINARY);
    SetConsoleOutputCP(65001);
    setlocale(LC_CTYPE, ".UTF-8");
#endif
    pthread_attr_t attributes;
    pthread_t t; /* a stack with room for the deepest calls allowed */
    if (pthread_attr_init(&attributes) || pthread_attr_setstacksize(&attributes, (size_t)1 << 28) || pthread_create(&t, &attributes, thread, (void *)program) || pthread_join(t, NULL))
        dl_error(NULL, "the program could not start");
    flush();
    if (reason) dl_drop(dl_of_text(reason));
    if (getenv("DEF_PHRASE_COUNT_OBJECTS")) fprintf(stderr, "objects left: %ld\n", dl_live);
    return 0;
}

int64_t dl_times(dl_value v, const dl_site *where) {
    if (v.tag == DL_FLOAT && v.as.f == (double)(int64_t)v.as.f) v = dl_int((int64_t)v.as.f);
    if (v.tag != DL_INT) dl_error(where, "repeat needs a whole number of times");
    return v.as.i;
}

/* ---- what a def promises */
_Noreturn void dl_broken(const dl_site *where, const char *said, int count, const char *const *names, const dl_value *values) {
    enum { MOST = 60 }; /* bytes of a value that are said */
    size_t size = strlen(said) + 32;
    for (int n = 0; n < count; n++) size += (names[n] ? strlen(names[n]) : 2) + MOST + 32;
    char *made = dl_allocate(NULL, size, 1), *end = made + sprintf(made, "%s%s", said, count ? ", and here " : "");
    for (int n = 0; n < count; n++) {
        dl_text shown = dl_shown(values[n]);
        size_t length = shown->length;
        const char *more = "", *quote = values[n].tag == DL_TEXT ? "\"" : "";
        if (length > MOST) for (length = MOST, more = "..."; length && ((unsigned char)shown->at[length] & 0xC0) == 0x80;) length--;
        end += sprintf(end, "%s%s is %s%.*s%s%s", !n ? "" : n == 1 && !names[0] ? ", where " : n + 1 < count ? ", " : " and ", names[n] ? names[n] : "it", quote, (int)length, shown->at, more, quote);
        dl_drop(dl_of_text(shown));
    }
    dl_text text = dl_text_new(made, (size_t)(end - made));
    free(made);
    dl_fail(where, text);
}
