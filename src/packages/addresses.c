/* What is asked for: a chapter of a book, or a whole package, at a version. A version is a tag of the repository: `random/v0.1.3` for
 * a chapter, `v1.2.0` for a whole package. */
#include <stdio.h>
#include <stdlib.h>
#include "addresses.h"

#define DIGITS "0123456789"
#define NAME_LETTERS "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ" DIGITS "-_"

/* ---- a need */
Need *needed(const char *book, const char *chapter, const char *version, const char *name) {
    Need *need = take(sizeof *need);
    *need = (Need){.book = book, .chapter = chapter, .version = version, .name = name};
    return need;
}
bool same_need(const Need *a, const Need *b) { return same(a->book, b->book) && same(a->chapter, b->chapter); }
const Need *found_in(const List *needs, const Need *need) {
    each(const Need, one, needs) if (same_need(one, need)) return one;
    return NULL;
}
const char *folder_in(const char *book, const char *chapter) { return *chapter ? form("%s/%s", book, chapter) : book; }
const char *address_of(const Need *need) { return folder_in(need->book, need->chapter); }
const char *tag_of(const Need *need) { return *need->chapter ? form("%s/%s", need->chapter, need->version) : need->version; }

/* ---- addresses and names */
static bool only_has(const char *text, const char *letters) { return !text[strspn(text, letters)]; }
bool is_address(const char *text) {
    if (!*text || *text == '-' || *text == '/' || text[strlen(text) - 1] == '/') return false;
    return !strstr(text, "..") && !strstr(text, "//") && only_has(text, NAME_LETTERS "./");
}
bool is_here(const char *address) { return !strncmp(address, "./", strlen("./")) || !strncmp(address, "../", strlen("../")); }
bool is_package_file(const char *text) { return is_def_file(text) && is_address(text); }
bool is_package_name(const char *text) { return *text && !same(text, "kernel") && only_has(text, NAME_LETTERS); }
/* the last word of the address, but for a version: `.../shapes/v2` is `shapes` */
const char *short_name(const char *address) {
    const char *last = last_name(address);
    bool version = last > address && *last == 'v' && last[1] && only_has(last + 1, DIGITS);
    return last_name(version ? folder_of(address) : address);
}

/* ---- versions */
enum { NUMBERS = 3 };
static bool numbers_of(const char *version, long *numbers) {
    const char *at = version;
    for (int i = 0; i < NUMBERS; i++) {
        if (*at++ != (i ? '.' : 'v') || *at < '0' || *at > '9') return false;
        char *end;
        numbers[i] = strtol(at, &end, 10);
        at = end;
    }
    return !*at;
}
bool is_version(const char *text) { long numbers[NUMBERS]; return numbers_of(text, numbers); }
bool is_newer(const char *version, const char *than) {
    long a[NUMBERS], b[NUMBERS];
    numbers_of(version, a), numbers_of(than, b);
    for (int i = 0; i < NUMBERS; i++) if (a[i] != b[i]) return a[i] > b[i];
    return false;
}

/* ---- lines and words */
List lines_of(const char *text) {
    List lines = {0};
    for (char *line; (line = next_line(&text));) push(&lines, copy(line, strcspn(line, "\r\n")));
    return lines;
}
List words_of(const char *line) {
    List words = {0};
    for (line += strspn(line, " \t"); *line; line += strspn(line, " \t")) {
        size_t length = strcspn(line, " \t");
        push(&words, copy(line, length));
        line += length;
    }
    return words;
}
bool is_indented(const char *line) { return *line == ' ' || *line == '\t'; }
void write_file(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    if (!file || fputs(text, file) < 0 || fclose(file)) fail(NULL, "cannot write %s", path);
}
