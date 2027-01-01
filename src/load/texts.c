/* Small steps on texts and lines. */
#include <limits.h>
#include <string.h>
#include "texts.h"

/* ---- texts */
bool starts(const char *text, const char *word, const char **rest) {
    size_t length = strlen(word);
    if (strncmp(text, word, length) || text[length] != ' ') return false;
    text += length;
    *rest = text + strspn(text, " ");
    return true;
}

/* whether NAME is at AT, which is in TEXT, as a whole word */
static bool is_word_at(const char *text, const char *at, const char *name, size_t length) {
    return !strncmp(at, name, length) && (at == text || !is_name_char(at[-1])) && !is_name_char(at[length]);
}

const char *replaced(const char *text, const char *name, const char *value) {
    Text out = {0};
    size_t length = strlen(name);
    const char *from = text;
    for (const char *at = text; *at;) {
        if (*at != *name || !is_word_at(text, at, name, length)) { at++; continue; }
        add(&out, "%.*s%s", (int)(at - from), from, value);
        from = at += length;
    }
    if (from == text) return text;
    add(&out, "%s", from);
    return out.at;
}

bool mentioned_in(const Line *line, const char *name) {
    size_t length = strlen(name);
    for (const char *at = line->text; (at = strstr(at, name)); at += length)
        if (is_word_at(line->text, at, name, length)) return true;
    return mentioned(&line->below, name);
}
bool mentioned(const List *lines, const char *name) {
    each(Line, line, lines) if (mentioned_in(line, name)) return true;
    return false;
}

const char *reaching(const char *text, const char *name) {
    size_t length = name ? strlen(name) : 0;
    for (const char *at = text; name && (at = strstr(at, name)); at += length)
        if (at[length] == '[' && (at == text || !is_name_char(at[-1]))) return at;
    return NULL;
}

/* ---- paths */
const char *folder_of(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? copy(path, slash - path) : ".";
}
const char *last_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}
bool is_def_file(const char *name) { /* not a hidden one: another compiler may be trying something there (source/lacking.c) */
    size_t length = strlen(name);
    return *name != '.' && length > strlen(".def") && same(name + length - strlen(".def"), ".def");
}

/* ---- records: a backslash, a tab and a line break are \\, \t and \n in them */
const char *escaped(const char *text) {
    static const char special[] = "\\\t\n";
    size_t plain = strcspn(text, special);
    if (!text[plain]) return text;
    Text out = {0};
    while (text[plain]) {
        char c = text[plain];
        add(&out, "%.*s\\%c", (int)plain, text, c == '\t' ? 't' : c == '\n' ? 'n' : '\\');
        text += plain + 1;
        plain = strcspn(text, special);
    }
    add(&out, "%s", text);
    return out.at;
}
char *unescaped(const char *text) {
    Text out = {0};
    add(&out, "%s", "");
    for (; *text; text++) {
        bool special = *text == '\\' && text[1];
        if (special) text++;
        add(&out, "%c", !special ? *text : *text == 't' ? '\t' : *text == 'n' ? '\n' : *text);
    }
    return out.at;
}

/* ---- lines */
bool has_item(const List *list, const void *item) {
    for (size_t i = 0; i < list->length; i++)
        if (list->at[i] == item) return true;
    return false;
}

static void add_lines(Text *out, const List *lines, int margin) {
    each(Line, line, lines) {
        add(out, "%*s%s\n", line->indent > margin ? line->indent - margin : 0, "", line->text);
        add_lines(out, &line->below, margin);
    }
}
const char *lines_text(const List *lines) {
    Text text = {0};
    int margin = INT_MAX;
    each(Line, line, lines) if (line->indent < margin) margin = line->indent;
    add(&text, "%s", "");
    add_lines(&text, lines, margin);
    if (text.length) text.at[--text.length] = 0; /* the last line break */
    return text.at;
}

Line *hook_substitute(const Line *line, size_t skip, const char *name, const char *value) {
    Line *made = take(sizeof *made);
    *made = *line;
    made->text = replaced(line->text, name, value);
    made->below = (List){0};
    for (size_t i = skip; i < line->below.length; i++) push(&made->below, hook_substitute(line->below.at[i], 0, name, value));
    return made;
}

List spliced(List lines, size_t at, List with) {
    List out = {0};
    for (size_t i = 0; i < at; i++) push(&out, lines.at[i]);
    for (size_t i = 0; i < with.length; i++) push(&out, with.at[i]);
    for (size_t i = at + 1; i < lines.length; i++) push(&out, lines.at[i]);
    return out;
}

void set_source(List *lines, Source *source) {
    each(Line, line, lines) {
        changes(&line->source, sizeof line->source);
        line->source = source;
        set_source(&line->below, source);
    }
}
void set_within(const List *lines, Word *word) {
    each(Line, line, lines) {
        line->within = word;
        set_within(&line->below, word);
    }
}
