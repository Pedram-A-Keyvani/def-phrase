/* Letters of a text in UTF-8, where one may be several bytes. */
#ifndef LETTERS_H
#define LETTERS_H
#include "../load/texts.h"

static inline bool starts_letter(char c) { return (c & 0xC0) != 0x80; }
static inline int letters_in(const char *text, int bytes) {
    int letters = 0;
    for (int i = 0; i < bytes && text[i]; i++) letters += starts_letter(text[i]);
    return letters;
}
/* where the letter COLUMN is, from 1: its first byte, or the end */
static inline int byte_of(const char *text, int column) {
    int at = 0;
    for (int seen = 0; text[at] && (seen += starts_letter(text[at])) < column; at++) {}
    return at;
}
static inline bool is_digit(char c) { return c >= '0' && c <= '9'; }
#endif
