/* Machines: words in C, as functions of C. `word3_0` is the first version of one, and `word3` picks a version by the values, for when
 * their kinds are known only as the app runs. */
#include <ctype.h>
#include "machines.h"
#include "values.h"

/* ---- names of places in C */
static bool is_letter_of_c(unsigned char c) { return c == '_' || (c < 0x80 && isalnum(c)); }
/* the number of the character at *AT, which is then past it */
static unsigned character(const unsigned char **at) {
    const unsigned char *c = *at;
    unsigned code = *c, more = 0;
    if (*c >= 0xF0) code = *c & 0x07, more = 3;
    else if (*c >= 0xE0) code = *c & 0x0F, more = 2;
    else if (*c >= 0xC0) code = *c & 0x1F, more = 1;
    for (c++; more && (*c & 0xC0) == 0x80; more--) code = code << 6 | (*c++ & 0x3F);
    *at = c;
    return code;
}
/* Letters, digits and `_` stay, a digit first has `_` before it, and any other character is `_U` and its number: `X₂` is `X_U2082`,
 * `1Δβ` is `_1_U0394_U03B2`. */
const char *c_name(const char *name) {
    Text out = {0};
    add(&out, "%s", *name >= '0' && *name <= '9' ? "_" : "");
    for (const unsigned char *c = (const unsigned char *)name; *c;) {
        if (is_letter_of_c(*c)) add(&out, "%c", *c++);
        else add(&out, "_U%04X", character(&c));
    }
    return out.at;
}
static size_t quoted_length(const char *s) { /* of a text or a character of C, with its quotes */
    const char *end = s + 1;
    while (*end && *end != *s) end += *end == '\\' && end[1] ? 2 : 1;
    return end - s + (*end != 0);
}
static size_t name_length(const char *s) {
    const char *end = s;
    while (*end && (is_letter_of_c(*end) || (unsigned char)*end >= 0x80)) end++;
    return end - s;
}
static const char *place_in_c(const Word *word, const char *name) {
    for (int n = 0; n < word->takes; n++) if (word->names[n] && same(word->names[n], name)) return c_name(name);
    return name;
}
/* the lines of its C, where a place that is no name of C (`X₂`) is written as one */
static void add_lines(Text *out, const List *lines, const Word *word) {
    each(const Line, line, lines) {
        add(out, "%*s", line->indent, "");
        for (const char *s = line->text; *s;) {
            bool quote = *s == '"' || *s == '\'';
            size_t name = quote ? 0 : name_length(s), length = quote ? quoted_length(s) : name ? name : 1;
            const char *part = copy(s, length);
            add(out, "%s", name ? place_in_c(word, part) : part);
            s += length;
        }
        add(out, "\n");
        add_lines(out, &line->below, word);
    }
}

/* ---- a version */
static bool gives_as_read(const Version *version) { return version->gives && takes(version->gives) & AS_READ; }
static const char *type_given(const Version *version) {
    if (!version->gives) return "void";
    return same(version->gives, "range") ? "struct dl_span_object" : in_c_named(version->gives)->type;
}
/* One that gives a range or a stream is written out where it is used, so that the loop that goes through what it makes sees how that
 * is made. */
static const char *always_inline(bool so) { return so ? " __attribute__((always_inline))" : ""; }
static void write_version(Text *out, const Word *word, int k) {
    const Version *version = word->versions.at[k];
    /* One with a C name is a helper that other C calls: the C compiler alone picks where it is written out, as for any C function,
     * since each one written into a loop that calls it would make the loop too big to run fast. */
    const char *how = word->c_name ? "static" : "static inline";
    add(out, "%s%s %s word%d_%d(const dl_site *where", how, always_inline(gives_as_read(version)), type_given(version), word->c_number, k);
    for (int n = 0; n < word->takes; n++) add(out, ", %s %s", in_c_named(version->given[n])->type, c_name(word->names[n]));
    add(out, ") {\n(void)where;\n#line %d %s\n", version->line->number + 1, quoted(version->line->file));
    add_lines(out, &version->line->below, word);
    add(out, "}\n");
}

/* ---- the one that picks */
/* whether the values are of the kinds a version is given; "" when it takes any */
static const char *test_of(const Word *word, const Version *version) {
    Text test = {0};
    for (int n = 0; n < word->takes; n++) {
        const char *given = version->given[n], *and = test.length ? " && " : "", *tag = in_c_named(given)->tag;
        bool items = !strncmp(given, "list of ", strlen("list of "));
        if (items) add(&test, "%sdl_items(a%d) == %s", and, n, in_c(ITEMS_OF(takes(given)))->tag);
        else if (tag) add(&test, "%sa%d.tag == %s", and, n, tag);
    }
    return test.length ? test.at : "";
}
static void pick_version(Text *out, const Word *word, int k) {
    const Version *version = word->versions.at[k];
    Text given = {0};
    add(&given, "where");
    for (int n = 0; n < word->takes; n++) {
        const char *field = in_c_named(version->given[n])->field;
        add(&given, field ? ", a%d.as.%s" : ", a%d", n, field);
    }
    const char *call = form("word%d_%d(%s)", word->c_number, k, given.at), *boxed = version->gives ? in_c_named(version->gives)->boxed : NULL;
    if (!version->gives) add(out, "{ %s; return dl_nothing(); }\n", call);
    else add(out, boxed ? "return %s(%s);\n" : "return %s%s;\n", boxed ? boxed : "", call);
}
static void none_fits(Text *out, const Word *word) {
    const Tokens *phrase = word->patterns.at[0];
    Text said = {0}, values = {0};
    for (int t = 0, n; t < phrase->length; t++) {
        const char *text = phrase->at[t].text;
        add(&said, "%s%s", t ? " " : "", is_slot(text, &n) ? word->names[n] : text);
    }
    for (int n = 0; n < word->takes; n++) add(&values, "%sa%d", n ? ", " : "", n);
    add(out, "dl_unfit(where, %s, %d, (dl_value[]){%s});\n", quoted(said.at), word->takes, word->takes ? values.at : "dl_nothing()");
}
static void write_picker(Text *out, const Word *word) {
    bool as_read = false;
    each(const Version, version, &word->versions) as_read |= gives_as_read(version);
    add(out, "static inline%s dl_value word%d(const dl_site *where", always_inline(as_read), word->c_number);
    for (int n = 0; n < word->takes; n++) add(out, ", dl_value a%d", n);
    add(out, ") {\n(void)where;\n");
    bool any_fits = false;
    for (size_t k = 0; k < word->versions.length && !any_fits; k++) {
        const char *test = test_of(word, word->versions.at[k]);
        any_fits = !*test;
        if (!any_fits) add(out, "if (%s) ", test);
        pick_version(out, word, k);
    }
    if (!any_fits) none_fits(out, word);
    add(out, "}\n");
}

void write_machine(Text *out, const Word *word) {
    for (size_t k = 0; k < word->versions.length; k++) write_version(out, word, k);
    write_picker(out, word);
}
/* C anywhere calls it by that name, with its places and then `where`. With one version it is that version, taking and giving its
 * kinds; with more, the one that picks, taking and giving values. */
void write_c_name(Text *out, const Word *word) {
    if (!word->c_name) return;
    if (word->does != CCODE || in_place_word(word)) fail(word->line, "a word with a C name is a C function: no indented, later or naming places, and no END");
    const Version *only = word->versions.length == 1 ? word->versions.at[0] : NULL;
    const char *function = form(only ? "word%d_0" : "word%d", word->c_number);
    add(out, "static %s %s(const dl_site *where", only ? type_given(only) : "inline dl_value", function);
    for (int n = 0; n < word->takes; n++) add(out, ", %s", only ? in_c_named(only->given[n])->type : "dl_value");
    add(out, ");\n#define %s(", word->c_name);
    for (int n = 0; n < word->takes; n++) add(out, "a%d, ", n);
    add(out, "where) %s(where", function);
    for (int n = 0; n < word->takes; n++) add(out, ", a%d", n);
    add(out, ")\n");
}
