/* A line as tokens: words, numbers, texts in quotes, and marks; and signs, apart from the values they stand beside. */
#include "signs.h"
#include "letters.h"

enum { LONGEST = 200 };
typedef struct {
    const Line *line;
    const char *text, *at; /* all of it, and where the reading is */
    bool opened;           /* the last is a sign before a value: `√-1` */
    int length;
    Token found[LONGEST];
} Reading;

static void add_token(Reading *reading, Kind kind, size_t length) { /* the next LENGTH letters */
    if (!length) return;
    if (reading->length == LONGEST) fail(reading->line, "the line is too long");
    const char *at = reading->at;
    const char *text = kind == STRING ? copy(at + 1, length - 2) : copy(at, length); /* without its quotes */
    reading->found[reading->length++] = (Token){kind, text, (int)(at - reading->text), (int)length};
    reading->at += length;
}

/* ---- words, and the signs beside them */
static bool in_word(unsigned char c) { return c >= 0x80 || is_name_char(c); }
static size_t word_length(const char *s) { /* `don't`, `number-words` */
    const char *at = s;
    while (in_word(*at) || ((*at == '\'' || *at == '-') && in_word(at[1]) && !is_digit(at[1]))) at++;
    return at - s;
}
static size_t without_signs(const Line *line, const char *s, size_t length) { /* at its end */
    while (length && (unsigned char)s[length - 1] >= 0x80) {
        const Sign *sign = sign_beside(line, s, length, false);
        if (!sign) break;
        length -= strlen(sign->text);
    }
    return length;
}
static void add_signs(Reading *reading, size_t length) { /* LENGTH letters of them, after a word: from the left */
    for (const char *end = reading->at + length; reading->at < end;) {
        size_t first = end - reading->at;
        for (const Sign *last; (last = sign_beside(reading->line, reading->at, first, false)) && strlen(last->text) < first;) first -= strlen(last->text);
        add_token(reading, SIGN, first);
    }
}
static void read_word(Reading *reading) {
    const char *s = reading->at;
    size_t length = word_length(s);
    if (is_name_here(reading->line, reading->text, s, length)) { add_token(reading, WORD, length); return; }
    const Sign *before = (unsigned char)*s >= 0x80 ? sign_beside(reading->line, s, strlen(s), true) : NULL;
    if (before) {
        add_token(reading, SIGN, strlen(before->text));
        reading->opened = true;
        return;
    }
    size_t alone = without_signs(reading->line, s, length);
    add_token(reading, WORD, alone);
    add_signs(reading, length - alone);
}

/* ---- the others */
static bool is_after_value(const Reading *reading) {
    if (!reading->length || reading->opened) return false;
    const Token *last = &reading->found[reading->length - 1];
    return last->kind != MARK || same(last->text, ")") || same(last->text, "]");
}
static bool starts_number(const Reading *reading) { /* `-3`, but not in `x-3` */
    const char *s = reading->at;
    return is_digit(*s) || (*s == '-' && is_digit(s[1]) && (!is_after_value(reading) || s[-1] == ' '));
}
static size_t number_length(const char *s) {
    size_t length = 1;
    while (is_digit(s[length]) || (s[length] == '.' && is_digit(s[length + 1]))) length++;
    return length;
}
static size_t text_length(const Line *line, const char *s) { /* with its quotes */
    const char *end = strchr(s + 1, '"');
    if (!end) fail(line, "a text without its closing quote");
    return end + 1 - s;
}
static bool is_comment(const char *s) { return s[0] == '/' && s[1] == '/'; }
static size_t mark_length(const char *s) {
    if (*s == '|') return strspn(s, "|"); /* `|-3|`: a sign after it is another word */
    size_t length = 0;
    while (s[length] && strchr("<>=!+-*/%&^~", s[length]) && !is_comment(s + length)) length++;
    return length ? length : 1;
}
static void read_next(Reading *reading) {
    const char *s = reading->at;
    bool number = starts_number(reading);
    reading->opened = false;
    if (*s == '"') add_token(reading, STRING, text_length(reading->line, s));
    else if (number) add_token(reading, NUMBER, number_length(s));
    else if (in_word(*s)) read_word(reading);
    else add_token(reading, MARK, mark_length(s));
}

static _Noreturn void fail_comment(const Reading *reading) {
    fail(reading->line, reading->at == reading->text ? "a comment is plain lines with --- under them, or === under what the file is"
                                                     : "a comment is not written after a line: write it over the line, with --- under it");
}
Tokens tokens_of(const Line *line, const char *text) {
    Reading reading; /* not cleared: there is room for many */
    reading.line = line, reading.text = reading.at = text, reading.opened = false, reading.length = 0;
    while (*reading.at) {
        if (*reading.at == ' ' || *reading.at == '\t') { reading.at++; continue; }
        if (is_comment(reading.at)) fail_comment(&reading);
        read_next(&reading);
    }
    Tokens tokens = {take((reading.length + 1) * sizeof(Token)), reading.length}; /* only the room it needs, and one empty after the last */
    if (tokens.length) memcpy(tokens.at, reading.found, tokens.length * sizeof(Token));
    return tokens;
}
