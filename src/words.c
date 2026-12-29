/* Loading: `resources`, and the words libraries define. The kernel reads `resources` and the three words that
 * declare an entry (`language`, `statement`, `mistake`); every other word of a line is an
 * entry some library declared, and what it does is the C of its hooks. A word defined earlier is
 * looser: a line is split by it first. */
#include "inside.h"
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

/* One hook: C that is compiled when first needed, together with the others not yet compiled; or
 * def-phrase, with `name` the table of the word being made (`hook define WORD`). */
typedef struct { Line *code; HookFunction function; const char *name; const char **arguments; } Slot;
typedef struct {
    const char *kind, *name; /* `language`, `statement` or `mistake`, or `flag`, a statement about a word; one or more words */
    Tokens words;            /* how a statement or flag is written: its name, or its `words` */
    const char *arguments[8]; /* the names in capitals in its `words`, in order: what a hook calls each */
    Slot *define, *body, *line;
    Slot *does;                /* the C beside a hook in def-phrase that only sets facts: they say it for a reader or a tool, it does it */
    Slot *read, *lines, *done; /* a language: its reader, of a word's body and of a program's lines, and what runs after */
    Slot *page;                /* a language: what it makes of the lines of a file that uses it, before any is read */
    Slot *command;             /* a language: the commands of `def-phrase` it knows, for a program it reads */
    const char *write, *because; /* a mistake: what is meant, and why */
    const char *title;       /* a statement that is a title in a word's body: of what, `proofs` for what always holds */
    bool writes;             /* a statement whose hook in def-phrase writes lines in its place, in a word's body too */
    bool says_sign;          /* a flag that says a sign is a place: only a sign is written there */
    Source *home;            /* the file that declared it: it reaches that file and those that use it */
} Entry;
typedef struct { Program *program; List loaded; List entries, pending; Word *last; /* the word defined last */ const char *app, *app_folder;
                 size_t writers; /* how many statements write lines in def-phrase */ const Hook *hook; const char *const *took; /* the hook in def-phrase that runs, and what it calls what it took */
                 size_t written; /* how often lines were, since a line that was not */ } Loading;

bool is_slot(const char *text, int *number) {
    if (text[0] != 'A' || text[1] < '0' || text[1] > '7' || text[2]) return false;
    if (number) *number = text[1] - '0';
    return true;
}
static bool starts(const char *text, const char *word, const char **rest) {
    size_t length = strlen(word);
    if (strncmp(text, word, length) || text[length] != ' ') return false;
    for (text += length; *text == ' ';) text++;
    *rest = text;
    return true;
}
#define LONGEST_PHRASE 64
static bool is_argument(Token token) {
    if ((token.kind != WORD && token.kind != STRING && token.kind != SIGN) || token.text[0] < 'A' || token.text[0] > 'Z') return false;
    for (const char *c = token.text; *c; c++) {
        if (!strncmp(c, "\xE2\x82", 2) && (unsigned char)c[2] >= 0x80 && (unsigned char)c[2] <= 0x89) { c += 2; continue; } /* `₀` to `₉`: X₂ */
        if (!(*c == '_' || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9'))) return false;
    }
    return true;
}
/* the libraries of a package's folder, by name: its .def files, in order */
static const char *libraries_in(const char *folder) {
    List names = names_in(folder);
    Text out = {0};
    for (size_t i = 0; i < names.length; i++) {
        const char *name = names.at[i];
        size_t length = strlen(name);
        if (length > 4 && !strcmp(name + length - 4, ".def")) add(&out, "%s%.*s", out.length ? ", " : "", (int)length - 4, name);
    }
    return out.length ? out.at : "none";
}
/* a def line with nothing indented under it, and no def line after it to share a body with. With only a
 * comment under it, its body is still to write, as the comment says: a language's command reads the program
 * without it. */
bool bodies_to_write;
static void no_body(const Word *word) {
    bool planned = comment_under(word->line->file, word->line->number);
    if (planned && bodies_to_write) return;
    if (planned) fail(word->line, "`%s` has only a comment under it: its lines are still to write, under the comment that says what they do", word->line->text);
    fail(word->line, "`%s` has no lines under it: its body is indented below it (def lines in a row share the body of the last)", word->line->text);
}
unsigned places_named(const Word *word, const List *names) {
    unsigned bits = 0;
    for (int n = 0; n < word->takes; n++)
        for (size_t i = 0; i < names->length; i++)
            if (word->names[n] && !strcmp(word->names[n], names->at[i])) bits |= 1u << n;
    return bits;
}
unsigned block_places(const Word *word) { return places_named(word, &word->block); }
unsigned later_places(const Word *word) { return places_named(word, &word->block) | places_named(word, &word->later); }
unsigned changed_places(const Word *word) { return word->does == TREE ? places_named(word, &word->changed) : 0; }
int decides_place(const Word *word) {
    for (int n = 0; word->decides && n < word->takes; n++)
        if (word->names[n] && !strcmp(word->names[n], word->decides)) return n;
    return -1;
}
static bool is_literal(const Word *word, const char *text) {
    for (size_t i = 0; i < word->literal.length; i++)
        if (!strcmp(word->literal.at[i], text)) return true;
    return false;
}
/* how many letters at S, up to END, are of a place's name: capitals, digits, `_` and subscripts */
static size_t place_length(const char *s, const char *end) {
    const char *at = s;
    while (at < end) {
        if (end - at > 2 && !strncmp(at, "\xE2\x82", 2) && (unsigned char)at[2] <= 0x89) { at += 3; continue; }
        if (!(*at == '_' || (*at >= 'A' && *at <= 'Z') || (at > s && *at >= '0' && *at <= '9'))) break;
        at++;
    }
    return at - s;
}
/* A place is in capitals, so what no letter of English is and stands right beside one is a sign: `NUMBER²` is
 * `NUMBER` and `²`. The files that see the word take the sign apart in their lines too. */
static Tokens signs_apart(Word *word, const Line *line, Tokens tokens, const char *text) {
    Tokens out = {take((3 * tokens.length + 1) * sizeof(Token)), 0};
    for (int t = 0; t < tokens.length; t++) {
        const Token token = tokens.at[t];
        const char *s = token.text, *end = s + token.length, *place = s;
        while (token.kind == WORD && place < end && (unsigned char)*place >= 0x80 && !place_length(place, end)) place++;
        size_t length = token.kind == WORD ? place_length(place, end) : 0;
        const char *rest = place + length;
        bool apart = length && *place >= 'A' && *place <= 'Z' && (place > s || rest < end) && (rest == end || (unsigned char)*rest >= 0x80);
        for (const char *c = rest; c < end && apart; c++) apart = (unsigned char)*c >= 0x80;
        if (!apart) { out.at[out.length++] = token; continue; }
        const char *from[] = {s, place, rest, end};
        for (int part = 0; part < 3; part++)
            if (from[part] < from[part + 1])
                out.at[out.length++] = (Token){part == 1 ? WORD : SIGN, copy(from[part], from[part + 1] - from[part]), token.at + (int)(from[part] - s), (int)(from[part + 1] - from[part])};
    }
    for (int t = 0; t < out.length; t++) {
        Token *token = &out.at[t];
        if (token->kind != SIGN) continue;
        Sign sign = {token->text, true, "", text, line->source};
        if (t) sign.before = out.at[t - 1].at + out.at[t - 1].length != token->at;
        for (size_t i = 0; i + 1 < word->signs.length; i += 2)
            if (!strcmp(word->signs.at[i], token->text)) sign.place = word->signs.at[i + 1];
        add_sign(&sign);
    }
    return out;
}
static void add_pattern(Word *word, Line *line, const char *text) {
    Tokens *pattern = take(sizeof *pattern);
    *pattern = signs_apart(word, line, tokens_of(line, text), text);
    for (size_t i = 0; i + 1 < word->signs.length; i += 2) { /* `ⁿ is N` */
        const char *sign = word->signs.at[i], *name = word->signs.at[i + 1];
        bool there = false;
        for (int t = 0; t < pattern->length; t++) there |= pattern->at[t].kind == SIGN && !strcmp(pattern->at[t].text, sign);
        if ((unsigned char)*sign < 0x80) fail(line, "there is no flag `%s is %s`", sign, name);
        if (!there || place_length(name, name + strlen(name)) != strlen(name))
            fail(line, "`%s is %s` calls a sign of the phrase by a name in capitals, as `ⁿ is N` does for `def NUMBERⁿ`: here no such sign stands right beside a place, or the name is not in capitals", sign, name);
        for (int t = 0; t < pattern->length; t++)
            if (pattern->at[t].kind == SIGN && !strcmp(pattern->at[t].text, sign)) pattern->at[t].text = name;
    }
    if (pattern->length > LONGEST_PHRASE) fail(line, "the phrase is too long");
    /* Arguments are written in capitals. Where all are A0, A1, ..., the number says which is
     * which; with other names, they count from the left. */
    bool named = false;
    for (int i = 0; i < pattern->length; i++) named |= is_argument(pattern->at[i]) && !is_slot(pattern->at[i].text, NULL) && !is_literal(word, pattern->at[i].text);
    for (int i = 0; i < pattern->length; i++) {
        Token *token = &pattern->at[i];
        int n = 0;
        if (!is_argument(*token) || is_literal(word, token->text)) continue;
        if (!named) is_slot(token->text, &n), word->names[n] = token->text;
        else {
            while (n < 8 && word->names[n] && strcmp(word->names[n], token->text)) n++;
            if (n == 8) fail(line, "a phrase takes eight arguments at most");
            word->names[n] = token->text;
            token->text = form("A%d", n);
        }
        for (size_t i = 0; i + 1 < word->signs.length && token->kind == SIGN; i += 2)
            if (!strcmp(word->signs.at[i + 1], word->names[n])) word->sign[n] = word->signs.at[i];
        bool listed = false;
        for (size_t w = 0; w < word->its_name.length && !listed; w++) listed = !strcmp(word->its_name.at[w], word->names[n]);
        if (listed) word->written |= 1u << n;
        if (word->has_its_name && !strcmp(word->has_its_name, word->names[n])) word->naming = n + 1;
    }
    bool fixed = false, seen[8] = {0};
    for (int i = 0; i < pattern->length; i++) {
        Token *token = &pattern->at[i];
        int n;
        if (is_slot(token->text, &n)) {
            if (seen[n]) fail(line, "%s is there twice", token->text);
            seen[n] = true;
            if (n + 1 > word->takes) word->takes = n + 1;
            fixed |= token->kind == STRING || token->kind == SIGN; /* "A0" takes a written text only, and a sign that is a place is itself */
        } else fixed = true;
    }
    if (!fixed) fail(line, "a phrase needs a word of its own");
    for (int n = 0; n < word->takes; n++)
        if (!seen[n]) fail(line, "%s is missing from the phrase", word->names[n] ? word->names[n] : form("A%d", n));
    push(&word->patterns, pattern);
}


/* ---- copies of a line with a name written as a value (for the hooks of flags) */
static bool is_name_char(char c) { return c == '_' || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static const char *replaced(const char *text, const char *name, const char *value) {
    Text out = {0};
    size_t n = strlen(name);
    for (const char *s = text; *s;) {
        bool whole = !strncmp(s, name, n) && (s == text || !is_name_char(s[-1])) && !is_name_char(s[n]);
        if (whole) add(&out, "%s", value), s += n;
        else add(&out, "%c", *s++);
    }
    return out.at ? out.at : "";
}
static Line *with_value(const Line *line, size_t skip, const char *name, const char *value) {
    Line *copy = take(sizeof *copy);
    *copy = *line;
    copy->text = replaced(line->text, name, value);
    copy->below = (List){0};
    for (size_t i = skip; i < line->below.length; i++) push(&copy->below, with_value(line->below.at[i], 0, name, value));
    return copy;
}
Line *hook_substitute(const Line *line, size_t skip, const char *name, const char *value) { return with_value(line, skip, name, value); }

/* ---- hooks: their C is written out, compiled together, and found by the line it is on */
static void flatten(Text *out, const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        add(out, "#line %d \"%s\"\n%*s%s\n", line->number, line->file, line->indent, "", line->text);
        flatten(out, &line->below);
    }
}
/* The hooks not compiled yet, compiled now: those of each file together, after the C they share,
 * with the file's folder where `#include "..."` looks. */
static void build_pending(Loading *loading) {
    List pending = loading->pending;
    loading->pending = (List){0};
    for (size_t first = 0; first < pending.length; first++) {
        if (!pending.at[first]) continue;
        Source *file = ((Slot *)pending.at[first])->code->source;
        Text source = {0};
        add(&source, "#include \"def-phrase.h\"\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n");
        for (size_t i = 0; i < file->hook_c.length; i++) flatten(&source, &((Line *)file->hook_c.at[i])->below);
        List mine = {0};
        Text numbers = {0};
        for (size_t i = first; i < pending.length; i++) {
            Slot *slot = pending.at[i];
            if (!slot || slot->code->source != file) continue;
            add(&source, "void HOOK(%d)(Hook *self) {\n", slot->code->number);
            add(&numbers, " %d", slot->code->number);
            flatten(&source, &slot->code->below);
            add(&source, "}\n");
            push(&mine, slot);
            if (i > first) pending.at[i] = NULL;
        }
        const char *slash = strrchr(file->path, '/');
        const char *hooks = hooks_of(source.at, slash ? copy(file->path, slash - file->path) : ".", numbers.at);
        for (size_t i = 0; i < mine.length; i++) {
            Slot *slot = mine.at[i];
            slot->function = hook_function(hooks, slot->code->number);
            if (!slot->function) fail(slot->code, "the hook did not compile");
        }
    }
}
static void run_def_hook(Loading *loading, Slot *slot, Hook *hook);
/* the C of a hook, compiled now if it is not yet: for the kernel to call after loading */
static HookFunction function_of(Loading *loading, Slot *slot) {
    if (!slot) return NULL;
    if (!slot->function) build_pending(loading);
    return slot->function;
}
static void run(Loading *loading, Slot *slot, Hook *hook) {
    if (!slot) return;
    if (slot->name) { run_def_hook(loading, slot, hook); return; }
    if (!slot->function) build_pending(loading);
    slot->function(hook);
}

/* ---- the entries a library declares */
/* `hook MOMENT`, alone on its line, with its C below; or `hook define NAME`, with def-phrase below */
static bool is_hook(Line *line, const char *moment, const char **name) {
    const char *rest, *hook = form("hook %s", moment);
    *name = NULL;
    if (!strcmp(line->text, hook)) return true;
    if (!starts(line->text, hook, &rest)) return false;
    Tokens said = tokens_of(line, rest);
    if ((!strcmp(moment, "define") || !strcmp(moment, "line") || !strcmp(moment, "body")) && said.length == 1 && is_argument(said.at[0]) && !is_slot(rest, NULL)) { *name = rest; return true; }
    fail(line, "a hook line is `hook define`, `hook body`, `hook line`, `hook read`, `hook lines`, `hook done` or `hook command` with its C below, or `hook define NAME`, `hook body NAME` or `hook line NAME` with def-phrase below");
}
static Slot *slot_of(Loading *loading, Line *line, const char *name, const char **arguments) {
    Slot *slot = take(sizeof *slot);
    slot->code = line, slot->name = name, slot->arguments = arguments;
    if (!line->below.length) fail(line, name ? "a hook needs its def-phrase below it" : "a hook needs its C below it");
    if (!name) push(&loading->pending, slot);
    return slot;
}
/* a line of a hook that sets a fact, with or without the dot of a sentence: a file may set facts before any language reads it */
static Tokens fact_tokens(const Line *line) {
    Tokens t = tokens_of(line, line->text);
    if (t.length && !strcmp(t.at[t.length - 1].text, ".")) t.length--;
    return t;
}
/* the facts a statement's hook in def-phrase sets to what it took (`LINE["prefer"] is "FILES"`), kept
 * with the entry: a language's reader can then know such a line wherever it is written */
static bool mentioned(const List *lines, const char *name);
static const char *fact_said(const Line *line, const char *name, const char *const *names, const char *const *args, const char **fact, bool *adding);
static List facts_of(const Entry *entry) {
    List facts = {0};
    const Slot *slot = !strcmp(entry->kind, "language") ? entry->define : entry->line;
    if (entry->body) push(&facts, "written by"), push(&facts, (void *)entry->name); /* a language's `hook body` writes its bodies */
    if (slot && !slot->name && mentioned(&slot->code->below, "BODY_WORDS")) push(&facts, "reads"), push(&facts, "def");
    if (!slot || !slot->name) return facts;
    const List *lines = &slot->code->below;
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        Tokens t = fact_tokens(line);
        if (t.length != 6 || strcmp(t.at[0].text, slot->name) || strcmp(t.at[1].text, "[") || t.at[2].kind != STRING || strcmp(t.at[4].text, "is")) continue;
        push(&facts, (void *)t.at[2].text), push(&facts, (void *)t.at[5].text);
    }
    return facts;
}
/* the names in capitals of how an entry is written, in order: what its hooks call what they take */
static void names_of(Entry *entry, const Line *line) {
    memset(entry->arguments, 0, sizeof entry->arguments);
    for (int t = 0, n = 0; t < entry->words.length; t++)
        if (is_argument(entry->words.at[t]) && entry->words.at[t].kind == WORD) {
            if (n == 8) fail(line, "a pattern takes 8 names in capitals at most");
            entry->arguments[n++] = entry->words.at[t].text;
        }
}
/* a statement says something of its line (`hook line`), or of the word it is written in (`hook define`): that one is a flag */
static const char *statement_kind(const Line *line) {
    bool of_line = false, of_word = false;
    for (size_t i = 0; i < line->below.length; i++) {
        const char *name;
        of_line |= is_hook(line->below.at[i], "line", &name), of_word |= is_hook(line->below.at[i], "define", &name);
    }
    if (of_line && of_word) fail(line, "a statement says something of its line, with `hook line`, or of a word, with `hook define`, not both");
    if (!of_line && !of_word) fail(line, "a statement needs `hook line`, or `hook define` when it is said of a word");
    return of_word ? "flag" : "statement";
}
/* the entry goes under its name, for the lines that say it and for messages */
static void known_as(Loading *loading, Entry *entry, List facts) {
    Declared *known = take(sizeof *known);
    Text starts = {0}; /* the words before the first name in capitals: `prefer` of `prefer FILES` */
    for (int t = 0; t < entry->words.length && !(is_argument(entry->words.at[t]) && entry->words.at[t].kind == WORD); t++)
        add(&starts, "%s%s", starts.length ? " " : "", entry->words.at[t].text);
    *known = (Declared){entry->kind, entry->name, entry->home, strcmp(entry->kind, "language") && starts.length ? starts.at : entry->name, entry->lines != NULL, entry->words, {0}, facts, entry->title,
                        !strcmp(entry->kind, "flag") && entry->define && entry->define->code && mentioned(&entry->define->code->below, "\"literal\"")};
    memcpy(known->names, entry->arguments, sizeof known->names);
    push(&loading->program->declared, known);
    push(&loading->entries, entry);
}
/* the lines of a hook in def-phrase only set facts: nothing runs for them */
static bool only_facts(const Slot *slot) {
    const char *fact;
    bool adding;
    for (size_t i = 0; i < slot->code->below.length; i++)
        if (!fact_said(slot->code->below.at[i], slot->name, slot->arguments, slot->arguments, &fact, &adding)) return false;
    return true;
}
/* An entry has one hook for each moment, or two: facts in def-phrase, and the C that does what they say */
static void hook_here(Entry *entry, Slot **place, Slot *made) {
    Slot *facts = *place && (*place)->name ? *place : made->name ? made : NULL, *c = facts == made ? *place : made;
    if (*place && (!facts || c->name || !only_facts(facts))) fail(made->code, "an entry has one `%s`, or two: one in def-phrase that only sets facts, and one in C", made->code->text);
    if (*place) *place = facts, entry->does = c;
    else *place = made;
}
static void declare(Loading *loading, Line *line, const char *kind, const char *name) {
    if (!strcmp(kind, "statement")) kind = statement_kind(line);
    Entry *entry = take(sizeof *entry);
    entry->kind = kind, entry->name = name;
    entry->home = line->source;
    Line named = *line;
    entry->words = tokens_of(&named, name); /* the name is how it is written, unless `words` says */
    if (!strcmp(kind, "statement") || !strcmp(kind, "flag") || !strcmp(kind, "mistake")) names_of(entry, line);
    for (size_t i = 0; i < line->below.length; i++) {
        Line *field = line->below.at[i];
        const char *rest, *name;
        bool word = !strcmp(kind, "statement") || !strcmp(kind, "flag") || !strcmp(kind, "mistake");
        bool mistake = !strcmp(kind, "mistake");
        if (mistake && starts(field->text, "write", &rest)) entry->write = rest;
        else if (mistake && starts(field->text, "because", &rest)) entry->because = rest;
        else if (mistake && !starts(field->text, "words", &rest)) fail(field, "a mistake has `words`, `write` and `because`");
        else if (starts(field->text, "words", &rest)) {
            if (!word) fail(field, "only a statement or a mistake is written with `words`");
            entry->words = tokens_of(field, rest);
            names_of(entry, field);
        } else if (is_hook(field, "define", &name)) {
            hook_here(entry, &entry->define, slot_of(loading, field, name, entry->arguments));
        } else if (is_hook(field, "body", &name)) {
            if (strcmp(kind, "language")) fail(field, "only a language reads a body");
            entry->body = slot_of(loading, field, name, entry->arguments);
        } else if (is_hook(field, "page", &name)) {
            if (strcmp(kind, "language")) fail(field, "only a language has `hook page`");
            entry->page = slot_of(loading, field, NULL, entry->arguments);
        } else if (is_hook(field, "read", &name) || is_hook(field, "lines", &name) || is_hook(field, "done", &name) || is_hook(field, "command", &name)) {
            if (strcmp(kind, "language")) fail(field, "only a language has `%s`", field->text);
            Slot **slot = !strcmp(field->text, "hook read") ? &entry->read : !strcmp(field->text, "hook lines") ? &entry->lines : !strcmp(field->text, "hook done") ? &entry->done : &entry->command;
            *slot = slot_of(loading, field, NULL, entry->arguments);
        } else if (is_hook(field, "line", &name)) {
            if (strcmp(kind, "statement")) fail(field, "only a statement has `hook line`");
            hook_here(entry, &entry->line, slot_of(loading, field, name, entry->arguments));
        } else fail(field, "an entry has `words` and hooks: `hook define`, `hook body` or `hook line`");
    }
    if (!strcmp(kind, "mistake")) {
        if (!entry->write || !entry->because) fail(line, "a mistake needs `write`, what the line means, and `because`, why");
        Mistake *mistake = take(sizeof *mistake);
        *mistake = (Mistake){entry->words, entry->write, entry->because, entry->home};
        push(&loading->program->mistakes, mistake);
    }
    entry->says_sign = !strcmp(kind, "flag") && entry->define && entry->define->code && mentioned(&entry->define->code->below, "\"signs\"");
    List facts = facts_of(entry);
    for (size_t f = 0; f + 1 < facts.length; f += 2) {
        if (strcmp(facts.at[f], "title of")) continue;
        entry->title = facts.at[f + 1];
        if (!is_title(name)) fail(line, "a title is one word with a capital, and a colon, as `Proofs:`");
    }
    entry->writes = !strcmp(kind, "statement") && entry->line->name && (!only_facts(entry->line) || mentioned(&entry->line->code->below, "\"instead\""));
    loading->writers += entry->writes;
    known_as(loading, entry, facts);
}
static bool declared(Loading *loading, Line *line) {
    static const char *kinds[] = {"language", "statement", "mistake"};
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++) {
        const char *rest;
        if (!starts(line->text, kinds[k], &rest)) continue;
        declare(loading, line, kinds[k], rest);
        return true;
    }
    return false;
}

/* the entry of a kind that the text starts with, the longest name first; `rest` is what follows */
static bool uses(const Source *from, const Source *home) {
    if (from == home) return true;
    for (size_t i = 0; from && i < from->uses.length; i++)
        if (from->uses.at[i] == home) return true;
    return false;
}
/* a NULL line asks among all entries, to say which file a line wants */
static bool reaches(const Entry *entry, const Line *line) {
    return !line || uses(line->source, entry->home) || (line->also && uses(line->also, entry->home));
}
/* what a file at `from` writes under `resources` for the file `path`: a file of its own package by its place in
 * the package (a folder gives its name), one of another package by that package's name first */
static const char *use_of(const char *from, const char *path, bool file) {
    const Package *in = package_of(path), *where = package_of(from);
    const char *whole = real_path(path);
    if (!in || !whole) return copy(strrchr(path, '/') + 1, strlen(strrchr(path, '/') + 1) - 4);
    const char *inside = whole + strlen(in->folder) + 1, *slash = file ? NULL : strchr(inside, '/');
    const char *name = slash ? copy(inside, slash - inside) : copy(inside, strlen(inside) - 4);
    if (in == where) return name;
    const char *home = where ? name_for(where, in) : in->path;
    return *in->chapter && !strchr(inside, '/') ? home : form("%s/%s", home, name); /* a chapter's name brings all its files */
}
const char *use_name(const char *from, const char *path) { return use_of(from, path, false); }
/* the same for the one file itself, even in a folder: `languages/NAME` */
static const char *use_file(const char *from, const char *path) { return use_of(from, path, true); }
static _Noreturn void unused(const Line *line, const Entry *entry) {
    /* a language by its own file, not all the languages of its folder */
    const char *file = entry->home->path, *use = strcmp(entry->kind, "language") ? use_name(line->file, file) : use_file(line->file, file);
    const char *needed = form("the resource `%s`", use), *more = more_uses(line->file, line->number, needed);
    fail(line, "cannot read this sentence without %s%s%s", needed, *more ? "; the file also needs " : "", more);
}

/* ---- the parts of a word. The lines right under its header and further in than the rest say something of it: a flag, or a
 * question, which whoever uses the word shows first. The rest is its body, and what always holds goes last, under the title
 * a library declares for it (`statement NAME`, whose hook sets `LINE["title of"]` to "proofs") */
typedef struct { List flags, needs, body, titled; /* of Titled */ } Parts;
#define PROOFS "proofs" /* the one title the kernel reads the lines of */
const char *title_of(const Program *program) {
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *entry = program->declared.at[i];
        if (entry->title && !strcmp(entry->title, PROOFS)) return entry->name;
    }
    return "";
}
/* what LINE is the title of, as a file that HEADER is in may write it; NULL when it is none */
static const char *titles(const Loading *loading, const Line *header, const Line *line) {
    if (!is_title(line->text)) return NULL;
    Text there = {0};
    for (size_t i = 0; i < loading->entries.length; i++) {
        const Entry *entry = loading->entries.at[i];
        if (!entry->title || !reaches(entry, header)) continue;
        if (!strcmp(line->text, entry->name)) return entry->title;
        add(&there, "%s`%s`", there.length ? " or " : "", entry->name);
    }
    if (there.length) fail(line, "`%s` is no title: only %s is one, after the body. What is said of the phrase goes over the body, further in than it", line->text, there.at);
    return NULL;
}
const List *titled(const Word *word, const char *of) {
    for (size_t i = 0; i < word->titled.length; i++) {
        const Titled *one = word->titled.at[i];
        if (!strcmp(one->of, of)) return &one->lines;
    }
    return NULL;
}
static Entry *written_by(Loading *loading, const Line *from, const char *kind, Line *line, Hook *hook);
static Parts parts_of(Loading *loading, const Line *header, bool has_body, Hook *hook) {
    Parts parts = {0};
    Titled *under = NULL;
    size_t about = has_body ? header->about : header->below.length;
    for (size_t i = 0; i < header->below.length; i++) {
        Line *line = header->below.at[i];
        const char *of;
        if (i < about) {
            if (line->below.length) fail(line->below.at[0], "what is said of a word is a line for each thing, with nothing under it");
            if (!line->also) line->also = header->also;
            bool flag = written_by(loading, line, "flag", line, hook);
            Entry *hidden = flag ? NULL : written_by(loading, NULL, "flag", line, hook);
            if (hidden) unused(line, hidden);
            push(flag ? &parts.flags : &parts.needs, line);
        } else if ((of = titles(loading, header, line))) {
            if (line->below.length) fail(line->below.at[0], "the lines of `%s` go right under it, not further in", line->text);
            for (size_t t = 0; t < parts.titled.length; t++)
                if (!strcmp(((Titled *)parts.titled.at[t])->title->text, line->text)) fail(line, "`%s` is here twice", line->text);
            if (under && !under->lines.length) fail(under->title, "`%s` has no lines under it", under->title->text);
            if (!parts.body.length) fail(line, "the lines of the body go over `%s`", line->text);
            under = take(sizeof *under), *under = (Titled){of, line, {0}};
            push(&parts.titled, under);
        } else push(under ? &under->lines : &parts.body, line);
    }
    memset(hook->args, 0, sizeof hook->args);
    if (under && !under->lines.length) fail(under->title, "`%s` has no lines under it", under->title->text);
    return parts;
}
/* HEADER without the flag FLAG */
static Line *without_flag(const Line *header, const Line *flag) {
    Line *made = take(sizeof *made);
    *made = *header, made->below = (List){0};
    for (size_t i = 0; i < header->below.length; i++) if (header->below.at[i] != flag) push(&made->below, header->below.at[i]);
    if (made->about) made->about--;
    return made;
}
static Entry *entry_of(Loading *loading, const Line *line, const char *kind, const char *text, const char **rest) {
    Entry *found = NULL;
    for (size_t i = 0; i < loading->entries.length; i++) {
        Entry *entry = loading->entries.at[i];
        const char *after;
        size_t length = strlen(entry->name);
        bool flagged = !strcmp(kind, "language") && !strncmp(text, entry->name, length) && text[length] == '[';
        if (flagged) after = text + length;
        if (!strcmp(entry->kind, kind) && reaches(entry, line) && (flagged || starts(text, entry->name, &after)) && (!found || length > strlen(found->name))) found = entry, *rest = after;
    }
    return found;
}
/* the tokens are the words of a statement or flag, its slots taking the words in their places */
static bool is_named(Token token) { return token.kind == WORD && is_argument(token); }
static bool written_as(const Tokens *pattern, const Line *line, const Tokens *tokens, const char **args) {
    int t = 0;
    for (int p = 0, n = 0; p < pattern->length; p++) {
        if (is_named(pattern->at[p])) { /* a name in capitals takes the words up to the next word of the pattern */
            if (t >= tokens->length) return false;
            Text all = {0};
            const Token *until = p + 1 < pattern->length ? &pattern->at[p + 1] : NULL;
            do {
                const Token one = tokens->at[t++]; /* a text keeps its quotes */
                add(&all, "%s%s", all.length ? " " : "", one.kind == STRING ? copy(line->text + one.at, one.length) : one.text);
            } while (t < tokens->length && (!until || (!is_named(*until) && strcmp(tokens->at[t].text, until->text))));
            args[n++] = all.at;
        } else {
            if (t >= tokens->length || strcmp(tokens->at[t].text, pattern->at[p].text)) return false;
            t++;
        }
    }
    return t == tokens->length;
}
static Entry *written_by(Loading *loading, const Line *from, const char *kind, Line *line, Hook *hook) {
    Tokens tokens = tokens_of(line, line->text);
    Entry *found = NULL;
    int most = -1;
    for (size_t i = 0; i < loading->entries.length; i++) {
        Entry *entry = loading->entries.at[i];
        const char *args[sizeof hook->args / sizeof *hook->args] = {0};
        if (strcmp(entry->kind, kind) || !reaches(entry, from) || !entry->words.length || !written_as(&entry->words, line, &tokens, args)) continue;
        if (entry->says_sign && (isalnum((unsigned char)*line->text) || strchr("_(\"", *line->text))) continue; /* `REST is positive` is a question */
        int own = 0; /* the most words of its own: `NAMES is changed` before `SIGN is NAME` */
        for (int t = 0; t < entry->words.length; t++) own += !is_named(entry->words.at[t]);
        if (own > most) found = entry, most = own, memcpy(hook->args, args, sizeof args);
    }
    if (!found) memset(hook->args, 0, sizeof hook->args);
    return found;
}

static const Package *package_at(const Source *source) {
    if (!source->package) ((Source *)source)->package = package_of(source->path);
    return source->package;
}
bool sees(const Line *line, const Word *word) {
    const Source *here = line->source, *home = word->line->source;
    if (word->within) { /* only what is in the same word says it */
        const Word *in = line->within;
        while (in && in != word->within) in = in->within;
        return in;
    }
    if (here == home) return true;
    if (word->own && package_at(here) != package_at(home) && (!line->words_of || package_at(line->words_of) != package_at(home)))
        return false; /* a step of its package's words, which other packages do not see */
    if (line->sees_all) return true;
    if (line->words_of && uses(line->words_of, home)) return true;
    for (size_t i = 0; i < here->uses.length; i++)
        if (here->uses.at[i] == home) return true;
    return false;
}
static void set_source(List *lines, Source *source) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        line->source = source;
        set_source(&line->below, source);
    }
}

static void set_within(const List *lines, Word *word) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        line->within = word;
        set_within(&line->below, word);
    }
}
/* The words written in the body of WORD, taken out of it: they are words of the file that its lines alone see */
static List nested_out(Word *word, List *body) {
    List nested = {0}, rest = {0};
    for (size_t i = 0; i < body->length; i++) push(((Line *)body->at[i])->nested ? &nested : &rest, body->at[i]);
    *body = rest;
    return word->inside = nested;
}

/* A line over the body that is a flag, and a question of a word there is too, says two things: neither is chosen */
static bool said_as(const Tokens *pattern, int p, const Tokens *tokens, int t) { /* each place takes one token, or a few in brackets */
    int n;
    if (p == pattern->length) return t == tokens->length;
    if (t >= tokens->length) return false;
    if (pattern->at[p].kind == STRING || !is_slot(pattern->at[p].text, &n)) return !strcmp(pattern->at[p].text, tokens->at[t].text) && said_as(pattern, p + 1, tokens, t + 1);
    return (tokens->at[t].kind != WORD || is_argument(tokens->at[t])) && said_as(pattern, p + 1, tokens, t + 1);
}
static void one_meaning(const Program *program) {
    for (size_t w = 0; w < program->words.length; w++) {
        const Word *word = program->words.at[w];
        for (size_t f = 0; f < word->flags.length; f++) {
            Line *line = word->flags.at[f];
            const Tokens tokens = tokens_of(line, line->text);
            for (size_t o = 0; o < program->words.length; o++) {
                const Word *other = program->words.at[o];
                if (other == word || other->naming || !sees(line, other)) continue;
                for (size_t k = 0; k < other->patterns.length; k++)
                    if (said_as(other->patterns.at[k], 0, &tokens, 0))
                        fail(line, "`%s` says two things here: it is a flag, and it asks `%s` of %s, line %d. Word that phrase another way", line->text, phrase_text(other, k), other->line->file, other->line->number);
            }
        }
    }
}

static Source *load_file(Loading *loading, const char *path, bool is_program);
const char *reaching(const char *text, const char *name) {
    size_t length = name ? strlen(name) : 0;
    for (const char *at = text; name && (at = strstr(at, name)); at += length)
        if (at[length] == '[' && (at == text || !is_name_char(at[-1]))) return at;
    return NULL;
}
static bool held(const List *list, const void *item) {
    for (size_t i = 0; i < list->length; i++)
        if (list->at[i] == item) return true;
    return false;
}
/* the .def files of a folder, in order; the file a package starts in is a program, so it is not one of them */
static List files_in(const char *folder) {
    List files = {0}, names = names_in(folder);
    const char *start = start_of(folder);
    for (size_t i = 0; i < names.length; i++) {
        const char *name = names.at[i];
        size_t length = strlen(name);
        if (length > 4 && !strcmp(name + length - 4, ".def") && (!start || strcmp(name, start))) push(&files, (void *)form("%s/%s", folder, name));
    }
    return files;
}
/* The app a file belongs to: its folder, or the nearest above it that has a package.txt. A file
 * only read, in a package that needs nothing and so has none, is of the repository it is in. */
const char *app_folder(const char *file) {
    const char *slash = strrchr(file, '/'), *here = slash ? copy(file, slash - file) : ".";
    const char *folder = real_path(here), *repository = NULL;
    while (folder && *folder) {
        if (is_there(form("%s/package.txt", folder))) return folder;
        if (!repository && is_there(form("%s/.git", folder))) repository = folder;
        const char *over = strrchr(folder, '/');
        folder = over ? copy(folder, over - folder) : NULL;
    }
    return reading_only && repository ? repository : here;
}
/* The files `NAME` means for a line: NAME.def, or every file of the folder NAME, beside the line's
 * file or at the top of its package; or a package that the line's package uses, by its name there, for
 * every file at its top (`lists`, `BOOK/lists`), and NAME/FILE for one of them. Anything else that has a
 * name twice is an error.
 * A file never means itself. */
typedef struct { const char *self, *name; const Line *line; const char *file, *folder; List files; } Search;
static void has_file(Search *search, const char *path) {
    const char *whole = real_path(path);
    if (!whole || !strcmp(whole, search->self)) return;
    if (search->file || search->folder) fail(search->line, "two libraries are called %s: %s and %s", search->name, search->file ? search->file : search->folder, path);
    search->file = path;
    push(&search->files, (void *)path);
}
static void has_folder(Search *search, const char *folder) {
    List found = files_in(folder);
    for (size_t f = 0; f < found.length; f++) {
        if (!strcmp(real_path(found.at[f]), search->self)) continue;
        if (search->file) fail(search->line, "two libraries are called %s: %s and %s", search->name, search->file, folder);
        search->folder = folder;
        push(&search->files, found.at[f]);
    }
}
static List named(const Line *line, const char *name) {
    const char *slash = strrchr(line->file, '/');
    const char *here = slash ? copy(line->file, slash - line->file) : ".";
    const Package *owner = package_of(line->file);
    const char *places[] = {here, owner->folder};
    List seen = {0};
    Search search = {real_path(line->file), name, line, NULL, NULL, {0}};
    for (int i = 0; i < 2; i++) {
        const char *place = real_path(places[i]);
        bool again = !place;
        for (size_t s = 0; !again && s < seen.length; s++) again = !strcmp(seen.at[s], place);
        if (again) continue;
        push(&seen, (void *)place);
        has_file(&search, form("%s/%s.def", places[i], name));
        has_folder(&search, form("%s/%s", places[i], name));
    }
    for (size_t i = 0; i < owner->needs.length && !search.files.length; i++) {
        const Package *package = owner->needs.at[i];
        const char *rest = after_name(name, owner->names.at[i]);
        if (!rest) continue;
        if (*rest) has_file(&search, form("%s/%s.def", package->folder, rest));
        has_folder(&search, *rest ? form("%s/%s", package->folder, rest) : package->folder);
        if (!search.files.length) fail(line, "%s has no library %s; its libraries are %s", package->path, rest, libraries_in(package->folder));
    }
    const char *why = search.files.length ? NULL : why_not_there(owner, name);
    if (why) fail(line, "%s", why);
    const char *itself = search.files.length ? NULL : real_path(form("%s/%s.def", here, name));
    if (itself && search.self && !strcmp(itself, search.self)) fail(line, "a file does not use itself: %s is this file", name);
    if (!search.files.length) fail(line, strchr(name, '/') ? "there is no library %s: is its package in package.txt? (`def-phrase add`)" : "there is no library %s", name);
    return search.files;
}
static void use(Loading *loading, Line *line, const char *name) {
    Tokens written = tokens_of(line, name); /* without a comment at its end */
    if (written.length) name = copy(name, written.at[written.length - 1].at + written.at[written.length - 1].length);
    /* `NAME from FILE`, `NAME as OTHER from FILE`: one shared name of the file, no words */
    const char *from = strstr(name, " from ");
    if (from) {
        const Line plain = {.file = line->file, .text = line->text, .number = line->number}; /* names, whatever signs are in them */
        Tokens said = tokens_of(&plain, copy(name, from - name));
        bool renamed = said.length == 3 && !strcmp(said.at[1].text, "as");
        if (said.length != 1 && !renamed) fail(line, "write `NAME from FILE` or `NAME as OTHER from FILE`");
        const char *wanted = said.at[0].text, *as = said.at[renamed ? 2 : 0].text, *file = from + strlen(" from ");
        List files = named(line, file);
        Global *found = NULL;
        for (size_t f = 0; f < files.length; f++) {
            Source *source = load_file(loading, files.at[f], false);
            for (size_t g = 0; g < loading->program->globals.length; g++) {
                Global *global = loading->program->globals.at[g];
                if (global->home == source && !strcmp(global->name, wanted)) {
                    if (found && found != global) fail(line, "%s shares `%s` twice", file, wanted);
                    found = global;
                }
                if (global->home == line->source && !strcmp(global->name, as)) fail(line, "this file shares a `%s` already: write `%s as OTHER from %s`", as, wanted, file);
            }
        }
        for (size_t f = 0; !found && f < files.length; f++) { /* a file that uses this one back: its resources are read, its lines not yet */
            const Source *source = load_file(loading, files.at[f], false);
            if (!source->read && source->using)
                fail(line, "%s and this file use each other (its line %d, `%s`), so neither can take a name the other shares: share `%s` in a file of its own, which both use",
                     file, source->using->number, source->using->text, wanted);
        }
        if (!found) fail(line, "%s shares no `%s`", file, wanted);
        for (size_t t = 0; t < line->source->takes.length; t++) {
            const Take *taken = line->source->takes.at[t];
            if (!strcmp(taken->name, as) && taken->global != found) fail(line, "`%s` is taken already: write `%s as OTHER from %s`", as, wanted, file);
        }
        Take *made = take(sizeof *made);
        *made = (Take){as, found};
        push(&line->source->takes, made);
        return;
    }
    /* `PACKAGE/kernel`, `PACKAGE/kernel as NAME`: the file reaches the kernel by that name */
    const char *called = NULL, *target = name, *as_at = strstr(name, " as ");
    if (as_at) target = copy(name, as_at - name), called = as_at + 4;
    const char *last = strrchr(target, '/');
    if (!strcmp(last ? last + 1 : target, "kernel")) {
        const char *as = called ? called : "kernel";
        for (const char *c = as; *c; c++)
            if (!is_name_char(*c)) fail(line, "write `.../kernel` or `.../kernel as NAME`, with one word for NAME");
        line->source->kernel = as;
        List files = named(line, target);
        for (size_t f = 0; f < files.length; f++) push(&line->source->uses, load_file(loading, files.at[f], false));
        return;
    }
    List files = named(line, name), used = {0};
    for (size_t f = 0; f < files.length; f++) {
        Source *source = load_file(loading, files.at[f], false);
        push(&used, source);
        push(&line->source->uses, source);
    }
    /* what one file of a folder declares, another may not declare again */
    for (size_t i = 0; i < loading->entries.length; i++) {
        const Entry *first = loading->entries.at[i];
        if (!held(&used, first->home)) continue;
        for (size_t j = i + 1; j < loading->entries.length; j++) {
            const Entry *second = loading->entries.at[j];
            if (second->home != first->home && held(&used, second->home) && !strcmp(first->kind, second->kind) && !strcmp(first->name, second->name))
                fail(line, "`%s %s` is declared in %s and in %s", !strcmp(first->kind, "flag") ? "statement" : first->kind, first->name, first->home->path, second->home->path);
        }
    }
}

static bool mentioned(const List *lines, const char *name) {
    size_t length = strlen(name);
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        for (const char *at = line->text; (at = strstr(at, name)); at += length) {
            bool starts_here = at == line->text || !is_name_char(at[-1]);
            if (starts_here && !is_name_char(at[length])) return true;
        }
        if (mentioned(&line->below, name)) return true;
    }
    return false;
}
/* the flag that says NAME is part of a phrase, as the library writes it: one whose hook adds to `WORD["literal"]`; NULL when
 * LINE sees none. A NULL line asks among all */
const char *literal_flag(const Program *program, const Line *line, const char *name) {
    for (size_t i = 0; i < program->declared.length; i++) {
        const Declared *entry = program->declared.at[i];
        if (!entry->says_literal || (line && !uses(line->source, entry->home) && !(line->also && uses(line->also, entry->home)))) continue;
        Text said = {0};
        for (int t = 0; t < entry->words.length; t++) add(&said, "%s%s", t ? " " : "", is_named(entry->words.at[t]) ? name : entry->words.at[t].text);
        return said.at;
    }
    return NULL;
}
/* whether the lines under LINE may say the phrase TEXT: they have its own words, all but one of them, which a question may say another way */
static bool may_say(const Line *line, const char *text) {
    Tokens phrase = tokens_of(line, text);
    int own = 0, missed = 0;
    for (int t = 0; t < phrase.length; t++) {
        const Token token = phrase.at[t];
        if (token.kind != WORD || is_argument(token)) continue;
        own++, missed += !mentioned(&line->below, token.text);
    }
    return missed <= (own > 1);
}
/* Whether HEADER, one of the words written INSIDE another, needs the place NAME of that one: it says it, or says a word beside it that does */
static bool needs_place(Loading *loading, const List *inside, size_t header, const char *name, List *asked) {
    const Line *line = inside->at[header];
    if (held(asked, line)) return false;
    push(asked, (void *)line);
    const char *rest = line->text;
    entry_of(loading, line, "language", line->text, &rest);
    Tokens phrase = tokens_of(line, rest);
    for (int t = 0; t < phrase.length; t++) if (!strcmp(phrase.at[t].text, name)) return false; /* its own */
    for (size_t body = header; body < inside->length; body++) { /* words in a row share the body of the last */
        const Line *under = inside->at[body];
        if (!under->below.length) continue;
        if (mentioned(&under->below, name) || said_by_sign(&under->below, name)) return true;
        for (size_t i = 0; i < inside->length; i++) {
            const Line *beside = inside->at[i];
            if (held(asked, beside)) continue;
            const char *said = beside->text;
            entry_of(loading, beside, "language", beside->text, &said);
            if (may_say(under, said) && needs_place(loading, inside, i, name, asked)) return true;
        }
        break;
    }
    return false;
}
static bool needed_inside(Loading *loading, const List *inside, const char *name) {
    for (size_t i = 0; i < inside->length; i++) {
        List asked = {0};
        if (needs_place(loading, inside, i, name, &asked)) return true;
    }
    return false;
}
/* A word written in another has the places of that one too, those that it or a word beside it says: they are no part of its phrase,
 * and each sentence that says it gives its own. A body in C has the kinds of its places written, so it takes only those of its phrase. */
static void add_around(Loading *loading, Word *word, const Entry *language) {
    const Word *outer = word->within;
    bool c = word->reads == BODY_VERSIONS && !word->translated;
    for (int n = 0; outer && n < outer->takes; n++) {
        const char *name = outer->names[n];
        bool own = false, says = mentioned(&word->line->below, name) || mentioned(&word->inside, name), needs = false;
        for (int m = 0; m < word->takes; m++) own |= !strcmp(word->names[m], name);
        for (size_t i = 0; !own && i < outer->inside.length && !needs; i++) {
            const Line *header = outer->inside.at[i];
            List asked = {0};
            if (header->number == word->line->number) needs = needs_place(loading, &outer->inside, i, name, &asked);
        }
        if (own || !(c ? says : needs)) continue;
        if (c && language->body) continue; /* what its language makes of it is its own */
        if (c) fail(word->line, "%s is a place of `%s`: C has only the places of its own phrase, so write %s in this one too", name, outer->line->text, name);
        if (later_places(outer) & 1u << n) {
            if (says) fail(word->line, "%s of `%s` is not worked out before that word runs, so a word in it cannot have it", name, outer->line->text);
            continue;
        }
        if (word->takes == 8) fail(word->line, "a word takes eight values at most, with those of the word it is in");
        word->around |= 1u << word->takes, word->names[word->takes++] = name;
    }
}

/* A word in capitals is an argument; one the body never uses is more likely an abbreviation. */
static void all_used(Loading *loading, const Word *word) {
    if (word->line->below.length && ((Line *)word->line->below.at[0])->wrong) return; /* what it uses is not known */
    for (int n = 0, number; n < word->takes; n++) {
        const char *name = word->names[n];
        if (is_slot(name, &number) || word->written & 1u << n || n == word->naming - 1 || word->around & 1u << n || mentioned(&word->line->below, name) || needed_inside(loading, &word->inside, name) || said_by_sign(&word->line->below, name)) continue; /* a name that gets what it gives */
        for (size_t i = 0; i < word->needs.length; i++) {
            List alone = {0};
            push(&alone, word->needs.at[i]);
            if (mentioned(&alone, name)) fail(word->needs.at[i], "%s is an argument that only this line uses, and it is further in than the body, so it is no line of it: write it as far in as the rest", name);
        }
        const char *flag = literal_flag(loading->program, word->line, name);
        fail(word->line, "%s is an argument, but the body never uses it%s", name, flag ? form(". If it is part of the phrase, write `%s` right under it, further in than the body", flag) : "");
    }
}

/* A place C cannot name is called by the numbers of its characters there (`X₂` is `X_U2082`): nothing else of the word may have that name. */
static void c_names_apart(const Word *word) {
    for (int n = 0; n < word->takes; n++) {
        const char *name = word->names[n], *in_c = c_name(name);
        if (!strcmp(name, in_c)) continue;
        for (int m = 0; m < word->takes; m++)
            if (m != n && !strcmp(c_name(word->names[m]), in_c)) fail(word->line, "%s and %s are both `%s` in C: call one of them something else", name, word->names[m], in_c);
        if (mentioned(&word->line->below, in_c)) fail(word->line, "%s is `%s` in C, and the C of this word has that name already: call one of them something else", name, in_c);
    }
}

static List spliced(List lines, size_t at, List with) {
    List out = {0};
    for (size_t i = 0; i < at; i++) push(&out, lines.at[i]);
    for (size_t i = 0; i < with.length; i++) push(&out, with.at[i]);
    for (size_t i = at + 1; i < lines.length; i++) push(&out, lines.at[i]);
    return out;
}

/* A def-phrase word `def W... A0`, with `A0 is taken as written`, that speaks of `self` is a modifier: in front of a
 * definition, it runs while compiling, with A0 the table of what is being made. */
static Word *modifier_word(Program *program, const Line *line, const char *text, const char **rest) {
    for (size_t i = 0; i < program->words.length; i++) {
        Word *word = program->words.at[i];
        if (word->does != TREE || word->takes != 1 || word->written != 1 || !sees(line, word)) continue;
        Tokens *pattern = word->patterns.at[0];
        if (pattern->length < 2 || strcmp(pattern->at[pattern->length - 1].text, "A0")) continue;
        const char *at = text;
        int p = 0;
        while (p < pattern->length - 1 && starts(at, pattern->at[p].text, &at)) p++;
        if (p == pattern->length - 1) { *rest = at; return word; }
    }
    return NULL;
}

/* ---- `self`: the language as the kernel has it, written as records, and taken back */
static const char *escaped(const char *text) {
    Text out = {0};
    add(&out, "%s", "");
    for (; *text; text++)
        if (*text == '\\') add(&out, "\\\\");
        else if (*text == '\t') add(&out, "\\t");
        else if (*text == '\n') add(&out, "\\n");
        else add(&out, "%c", *text);
    return out.at;
}
/* a record's value as it was: \\, \t and \n are a backslash, a tab and a line break */
static char *unescaped(const char *text) {
    Text out = {0};
    add(&out, "%s", "");
    for (; *text; text++)
        if (*text == '\\' && text[1]) text++, add(&out, "%c", *text == 't' ? '\t' : *text == 'n' ? '\n' : *text);
        else add(&out, "%c", *text);
    return out.at;
}
const char *place_text(const Word *word, Token slot) {
    int n = 0;
    is_slot(slot.text, &n);
    return slot.kind == SIGN && word->sign[n] ? word->sign[n] : word->names[n];
}
/* whether token T of a phrase stands right beside the one before it: a sign and its place */
bool beside(const Tokens *pattern, int t) {
    const Token *token = &pattern->at[t], *before = t ? token - 1 : NULL;
    return before && (token->kind == SIGN || before->kind == SIGN) && before->at + before->length == token->at;
}
static const char *phrase_of(const Word *word, const Tokens *pattern) {
    Text said = {0};
    for (int t = 0, n; t < pattern->length; t++) add(&said, "%s%s", t && !beside(pattern, t) ? " " : "", pattern->at[t].kind != STRING && is_slot(pattern->at[t].text, &n) ? place_text(word, pattern->at[t]) : pattern->at[t].text);
    return said.at;
}
const char *phrase_text(const Word *word, size_t k) { /* a `.` at the end is written right after the last word */
    const char *said = phrase_of(word, word->patterns.at[k]);
    size_t length = strlen(said);
    return length > 2 && !strcmp(said + length - 2, " .") ? form("%.*s.", (int)length - 2, said) : said;
}
/* the lines as written, indented as they are under the first */
static void body_text(Text *out, const List *lines, int margin) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        add(out, "%*s%s\n", line->indent > margin ? line->indent - margin : 0, "", line->text);
        body_text(out, &line->below, margin);
    }
}
/* how a word's body is read, as a hook in def-phrase names it */
static void facts(Text *out, int depth, const Source *source, const Word *original, bool made) {
    const char *clash;
    Word as = as_seen(source, original, &clash), *word = &as;
    add(out, "%d\thas its name\ts\t%s\n%d\tlanguage\ts\t%s\n", depth, word->naming ? escaped(word->names[word->naming - 1]) : word->has_its_name ? escaped(word->has_its_name) : "", depth, word->language);
    if (!made) { /* one of the words there are */
        Line here = {.source = (Source *)source};
        add(out, "%d\tis seen\tb\t%d\n", depth, sees(&here, original));
        for (size_t i = 0; i < original->facts.length; i++) { /* what flags of a library say of it, for that library */
            const FactKept *kept = original->facts.at[i];
            if (fact_in(&original->facts, kept->name) == kept->value) add(out, "%d\t%s\ts\t%s\n", depth, escaped(kept->name), escaped(kept->value));
        }
        return;
    } /* the word being made: what a hook may set */
    const char *reads = word->reads == BODY_NONE ? "nothing" : word->reads == BODY_VERSIONS ? "c" : word->reader ? word->reader : "";
    add(out, "%d\treads\ts\t%s\n%d\tliteral\tl\t\n", depth, reads, depth);
    for (size_t i = 0; i < word->literal.length; i++) add(out, "%d\t\ts\t%s\n", depth + 1, escaped(word->literal.at[i]));
    if (!word->line) return;
    /* for a hook that writes lines: what is under the word or the statement as written, the names of the places, and the lines */
    Text text = {0};
    add(&text, "%s", "");
    int margin = INT_MAX;
    for (size_t i = 0; i < word->line->below.length; i++) {
        const Line *line = word->line->below.at[i];
        if (line->indent < margin) margin = line->indent;
    }
    body_text(&text, &word->line->below, margin);
    if (text.length) text.at[--text.length] = 0;
    add(out, "%d\ttext\ts\t%s\n%d\tplaces\tl\t\n", depth, escaped(text.at), depth);
    for (int n = 0; n < word->takes; n++) add(out, "%d\t\ts\t%s\n", depth + 1, escaped(word->names[n]));
    add(out, "%d\tlines\tl\t\n%d\tinstead\tl\t\n", depth, depth);
}
static const char *const SECTIONS[][2] = {{"languages", "language"}, {"statements", "statement"}, {"flags", "flag"}};
enum { SECTION_COUNT = sizeof SECTIONS / sizeof *SECTIONS };
static const char *state_of(Loading *loading, const Source *source, const Word *definition) {
    Text out = {0};
    add(&out, "0\twords\tt\t\n");
    for (size_t i = 0; i < loading->program->words.length; i++) {
        Word *word = loading->program->words.at[i];
        for (size_t k = 0; k < word->patterns.length; k++) {
            add(&out, "1\t%s\tt\t\n", escaped(phrase_of(word, word->patterns.at[k])));
            facts(&out, 2, source, word, false);
        }
    }
    for (size_t s = 0; s < SECTION_COUNT; s++) {
        add(&out, "0\t%s\tt\t\n", SECTIONS[s][0]);
        for (size_t i = 0; i < loading->entries.length; i++) {
            Entry *entry = loading->entries.at[i];
            if (!strcmp(entry->kind, SECTIONS[s][1])) add(&out, "1\t%s\ts\t%s\n", entry->name, entry->name);
        }
    }
    if (loading->last) { add(&out, "0\tlast word\tt\t\n"); facts(&out, 1, source, loading->last, false); }
    if (definition) {
        add(&out, "0\tdefinition\tt\t\n"), facts(&out, 1, source, definition, true);
        if (loading->hook) { /* what a hook took, and the phrase of a word that is only being made */
            add(&out, "1\tphrase\ts\t%s\n1\ttook\tt\t\n", loading->hook->phrase ? escaped(loading->hook->phrase) : "");
            for (int n = 0; n < 8; n++)
                if (loading->took[n] && loading->hook->args[n]) add(&out, "2\t%s\ts\t%s\n", loading->took[n], escaped(loading->hook->args[n]));
        }
    }
    return out.at;
}
/* 1 + the place of the word called NAME, or 0 */
static int place_called(const Word *word, const char *name) {
    for (int n = 0; n < word->takes; n++)
        if (word->names[n] && !strcmp(word->names[n], name)) return n + 1;
    return 0;
}
/* sets a fact of the word being made; false when there is no such fact or it cannot be so */
static bool set_fact(Word *word, const char *field, const char *value) {
    if (!strcmp(field, "has its name")) word->has_its_name = *value ? copy(value, strlen(value)) : NULL, word->naming = place_called(word, value);
    else if (!strcmp(field, "c name")) {
        if (!*value || (!isalpha((unsigned char)*value) && *value != '_')) return false;
        for (const char *at = value; *at; at++)
            if (!isalnum((unsigned char)*at) && *at != '_') return false;
        word->c_name = copy(value, strlen(value));
    }
    else if (!strcmp(field, "reads") && !strcmp(value, "nothing")) word->reads = BODY_NONE;
    else if (!strcmp(field, "reads") && !strcmp(value, "c")) word->does = CCODE, word->reads = BODY_VERSIONS; /* the kernel reads its `given` lines */
    else if (!strcmp(field, "reads") && *value) word->does = TREE, word->reads = BODY_WORDS, word->reader = value; /* a language reads it */
    else if (!strcmp(field, "literal")) word->literal = (List){0}; /* its items follow */
    else if (!strcmp(field, "lines")) word->said = (List){0};      /* and here */
    else if (!strcmp(field, "instead")) word->instead = (List){0}; /* and here */
    else return false;
    return true;
}
/* the line's file changed a fact of a word: kept with the file, for its lines and its users' */
static void change(Program *program, Source *source, Word *word, const char *field, const char *value) {
    static const char *names[] = {"has its name"};
    for (int f = 0; f < FACTS; f++) {
        const char *clash;
        Word as = as_seen(source, word, &clash);
        int said = place_called(word, value);
        if (strcmp(field, names[f]) || (said == fact_of(&as, f) && !clash)) continue;
        Change *made = take(sizeof *made);
        *made = (Change){word, f, said};
        push(&source->changes, made);
        program->version++;
    }
}
/* Brackets and commas group a line, so no phrase has them. */
static void marks_right(const Word *word, Line *line) {
    for (size_t k = 0; k < word->patterns.length; k++) {
        const Tokens *pattern = word->patterns.at[k];
        for (int t = 0; t < pattern->length; t++) {
            const Token *token = &pattern->at[t];
            if (token->kind == STRING) continue;
            if (strchr("()[],", token->text[0]) && !token->text[1]) fail(line, "`%s` is not part of a phrase: brackets and commas group a line", token->text);
        }
    }
}

static Entry *entry_named(Loading *loading, const char *kind, const char *name) {
    for (size_t i = 0; i < loading->entries.length; i++) {
        Entry *entry = loading->entries.at[i];
        if (!strcmp(entry->kind, kind) && !strcmp(entry->name, name)) return entry;
    }
    return NULL;
}
/* every phrase there is, spelled once, with its word */
typedef struct { const char *said; Word *word; } Spelled;
static List spelled(const Program *program) {
    List all = {0};
    for (size_t i = 0; i < program->words.length; i++) {
        Word *word = program->words.at[i];
        for (size_t k = 0; k < word->patterns.length; k++) {
            Spelled *one = take(sizeof *one);
            *one = (Spelled){phrase_of(word, word->patterns.at[k]), word};
            push(&all, one);
        }
    }
    return all;
}
/* takes back what was told: the kernel's sections change the language, the rest is kept */
static void take_back(Loading *loading, const Line *where, const char *given, Word *definition) {
    Program *program = loading->program;
    Text data = {0};
    add(&data, "%s", "");
    List phrases = {0}; /* of Spelled, once one is asked for */
    const char *section = "", *name = "", *field = "";
    for (const char *at = program->told; *at;) {
        const char *end = strchr(at, '\n');
        if (!end) break;
        char *record = copy(at, end - at);
        at = end + 1;
        char *key = strchr(record, '\t'), *kind = key ? strchr(key + 1, '\t') : NULL, *value = kind ? strchr(kind + 1, '\t') : NULL;
        if (!value) continue;
        const char *whole = copy(record, strlen(record));
        *key++ = 0, *kind++ = 0, *value++ = 0;
        int depth = atoi(record);
        if (!depth) section = key;
        bool kernels = !strcmp(section, "words") || !strcmp(section, "last word") || !strcmp(section, "definition");
        int entries = -1;
        for (int s = 0; s < SECTION_COUNT; s++)
            if (!strcmp(section, SECTIONS[s][0])) entries = s;
        if (!kernels && entries < 0) { add(&data, "%s\n", whole); continue; }
        if (!strcmp(section, "definition") && depth == 1 && definition) set_fact(definition, field = key, value);
        if (!strcmp(section, "definition") && depth == 2 && definition && !strcmp(field, "literal")) push(&definition->literal, copy(value, strlen(value)));
        if (!strcmp(section, "definition") && depth == 2 && definition && !strcmp(field, "lines")) push(&definition->said, unescaped(value)), definition->translated = true;
        if (!strcmp(section, "definition") && depth == 2 && definition && !strcmp(field, "instead")) push(&definition->instead, unescaped(value));
        if (!strcmp(section, "words") && depth == 1) name = key;
        if (!strcmp(section, "words") && depth == 2) {
            bool found = false;
            if (!phrases.length) phrases = spelled(program);
            for (size_t i = 0; i < phrases.length; i++) {
                const Spelled *one = phrases.at[i];
                if (strcmp(one->said, name)) continue;
                const char *kept = fact_in(&one->word->facts, key);
                if (strcmp(key, "has its name") && strcmp(key, "language") && strcmp(key, "is seen") && (!kept || strcmp(escaped(kept), value)))
                    fail(where, "of a word there is, only `has its name` can be changed, not `%s`", key);
                if (!strcmp(key, "has its name") && *value && !place_called(one->word, value)) fail(where, "`%s` has no place %s", name, value);
                change(program, where->source, one->word, key, value), found = true;
            }
            if (!found) fail(where, "there is no word `%s`", name);
        }
        if (entries >= 0 && depth == 1 && !entry_named(loading, SECTIONS[entries][1], key)) { /* another name for an entry */
            Entry *same = entry_named(loading, SECTIONS[entries][1], value);
            if (!same) fail(where, "there is no %s `%s`", SECTIONS[entries][1], value);
            Entry *entry = take(sizeof *entry);
            *entry = *same;
            entry->name = key;
            entry->home = where->source; /* the new name reaches as far as what this file defines */
            Line named = *where;
            if (strcmp(entry->kind, "language")) entry->words = tokens_of(&named, key); /* its names in capitals, in the same order */
            known_as(loading, entry, facts_of(entry));
        }
    }
    self_wrote(where->source, given, data.at);
}
/* the language that reads a file's own lines: the one with `hook lines` that the file uses */
static Entry *reader_of(Loading *loading, const Source *file) {
    Line at = {0};
    at.source = (Source *)file;
    Entry *found = NULL;
    for (size_t i = 0; i < loading->entries.length; i++) {
        Entry *entry = loading->entries.at[i];
        if (!entry->lines || !reaches(entry, &at)) continue;
        if (found && found->lines != entry->lines) fail(NULL, "two languages read the lines of %s: `%s` and `%s`", file->path, found->name, entry->name);
        found = entry;
    }
    return found;
}
static void lines_reader(Loading *loading, const Source *file) {
    Entry *found = reader_of(loading, file);
    loading->program->read_lines = found ? function_of(loading, found->lines) : NULL;
    loading->program->done_lines = found ? function_of(loading, found->done) : NULL;
    loading->program->language = found ? found->name : NULL;
}
/* the commands of the languages the program uses, that of its own lines first */
static void commands_of(Loading *loading) {
    Program *program = loading->program;
    const Entry *mine = reader_of(loading, program->top);
    const Line at = {.source = program->top};
    if (mine && mine->command) push(&program->commands, (void *)function_of(loading, mine->command));
    for (size_t i = 0; i < loading->entries.length; i++) {
        const Entry *entry = loading->entries.at[i];
        if (entry != mine && entry->command && reaches(entry, &at)) push(&program->commands, (void *)function_of(loading, entry->command));
    }
}
/* The lines that the files HOME uses put around what runs while compiling, with HOME's name for the
 * kernel: how `self` is filled and given back is theirs to say, in their own words. */
void wrap(List *out, const Line *where, const Source *home, bool first) {
    size_t before = out->length;
    for (size_t i = 0; i < home->uses.length; i++) {
        const Source *used = home->uses.at[i];
        const List *wraps = first ? &used->runs_first : &used->runs_last;
        for (size_t w = 0; w < wraps->length; w++) {
            const Wrap *wrap = wraps->at[w];
            for (size_t l = 0; l < wrap->line->below.length; l++) push(out, with_value(wrap->line->below.at[l], 0, wrap->name, home->kernel));
        }
    }
    const char *slash = strrchr(home->path, '/');
    if (out->length == before)
        fail(where, "%s runs lines while compiling, but the kernel file it uses does not say what runs %s them: a statement there sets `LINE[\"runs %s\"]`",
             slash ? slash + 1 : home->path, first ? "before" : "after", first ? "first" : "last");
}
static void run_self(Loading *loading, const Line *where, List lines, Word *definition) {
    lines_reader(loading, where->source);
    /* a modifier's lines are its own file's, run for the file it is written in */
    const Source *home = lines.length ? ((Line *)lines.at[0])->source : NULL;
    const char *given = self_view(loading->program, where, &lines, where->source, home);
    wrap(&lines, where, home, false);
    const char *said = compile_time(loading->program, where, lines, form("%s%s", state_of(loading, where->source, definition), given));
    fputs(said, stderr); /* what the lines said, while compiling */
    take_back(loading, where, given, definition);
}

/* `NAME["FACT"] is VALUE`, or `add VALUE to NAME["FACT"]`, with VALUE a number, a text, true or
 * false, or a name of the pattern: the fact and the value, with what `words` took written in for
 * the pattern's names (in a text too); NULL when the line is something else */
static const char *fact_said(const Line *line, const char *name, const char *const *names, const char *const *args, const char **fact, bool *adding) {
    Tokens t = fact_tokens(line);
    int at = t.length == 6 && !strcmp(t.at[4].text, "is") ? 0 : t.length == 7 && !strcmp(t.at[0].text, "add") && !strcmp(t.at[2].text, "to") ? 3 : -1;
    if (at < 0 || line->below.length || strcmp(t.at[at].text, name) || strcmp(t.at[at + 1].text, "[") || t.at[at + 2].kind != STRING || strcmp(t.at[at + 3].text, "]")) return NULL;
    Token value = t.at[at ? 1 : 5];
    int n;
    *fact = t.at[at + 2].text, *adding = at != 0;
    for (n = 0; n < 8; n++)
        if (value.kind == WORD && names[n] && args[n] && !strcmp(value.text, names[n])) return args[n];
    if (value.kind == WORD && (!strcmp(value.text, "true") || !strcmp(value.text, "false"))) return value.text[0] == 't' ? "1" : "0";
    if (value.kind == STRING) {
        const char *text = value.text;
        for (n = 0; n < 8; n++)
            if (names[n] && args[n]) text = replaced(text, names[n], args[n]);
        return text;
    }
    return value.kind == NUMBER ? value.text : NULL;
}
/* whether LINE is the line of a word, after the words before its language */
static bool begins_word(Loading *loading, const Line *line) {
    const char *text = line->text, *rest;
    while (modifier_word(loading->program, line, text, &rest)) text = rest;
    return entry_of(loading, line, "language", text, &rest);
}
const char *fact_in(const List *facts, const char *name) {
    for (size_t i = facts->length; i--;) {
        const FactKept *kept = facts->at[i];
        if (!strcmp(kept->name, name)) return kept->value;
    }
    return NULL;
}
void keep_fact(List *facts, const char *name, const char *value, const Line *line) {
    FactKept *kept = take(sizeof *kept);
    *kept = (FactKept){copy(name, strlen(name)), copy(value, strlen(value)), line};
    push(facts, kept);
}
/* The facts of a word that say one thing of it each, and where they are kept. What sets more than that is in `set_fact`. */
typedef struct { const char *name; enum { A_TRUTH, A_NAME, NAMES /* a List of char, that `add` adds to */ } is; size_t at; } WordFact;
static const WordFact word_facts[] = {
    {"literal", NAMES, offsetof(Word, literal)},        /* words in capitals that are part of the phrase */
    {"is its name", NAMES, offsetof(Word, its_name)},   /* places whose value is the name written there, as a text */
    {"signs", NAMES, offsetof(Word, signs)},            /* signs that are places, each with what the place is called */
    {"indented", NAMES, offsetof(Word, block)},         /* places that are the lines under the line */
    {"later", NAMES, offsetof(Word, later)},            /* places worked out where the word's C uses them */
    {"is changed", NAMES, offsetof(Word, changed)},     /* places that are the caller's names, which the word sets */
    {"decides", A_NAME, offsetof(Word, decides)},
    {"ends", A_TRUTH, offsetof(Word, ends)},
    {"stops", A_TRUTH, offsetof(Word, stops)},
    {"own", A_TRUTH, offsetof(Word, own)},
    {"outside", A_TRUTH, offsetof(Word, outside)},
    {"is the result", A_TRUTH, offsetof(Word, is_result)},
    {"is the end", A_TRUTH, offsetof(Word, is_end)},
};
/* what the kernel does for a fact that a hook in def-phrase sets */
static void set_said(Hook *hook, const Line *line, const char *fact, const char *value, bool adding) {
    bool yes = !strcmp(value, "1");
    if (!strcmp(fact, "instead")) { /* a line to read in the place of this one */
        if (!adding) fail(line, "lines are added one after another: `add \"...\" to %s[\"instead\"]`", hook->word ? "WORD" : "LINE");
        push(&hook->instead, (void *)value);
        return;
    }
    if (!hook->word) { /* a statement's line */
        if (!strcmp(fact, "shared c") && !adding) { if (yes) push(&hook->program->shared, hook->line); }
        else if (!strcmp(fact, "hook c") && !adding) { if (yes) push(&hook->line->source->hook_c, hook->line); }
        else if ((!strcmp(fact, "runs first") || !strcmp(fact, "runs last")) && !adding) {
            if (!hook->line->below.length) fail(hook->line, "the lines to run go under this one");
            Wrap *made = take(sizeof *made);
            *made = (Wrap){hook->line, value};
            push(!strcmp(fact, "runs first") ? &hook->line->source->runs_first : &hook->line->source->runs_last, made);
        }
        else if (!strcmp(fact, "links with") && !adding) {
            for (const char *at = value; *at; at++)
                if (!isalnum((unsigned char)*at) && !strchr("+-_.", *at)) fail(line, "a library of C is said by its name alone, as `sqlite3`: not `%s`", value);
            push(&hook->program->links, (void *)value);
        }
        else if (!strcmp(fact, "title of") && !adding) fail(hook->line, "`%s` is a title: it goes over lines of a word's body", hook->line->text);
        else { /* a fact for the language that reads the line: the line is kept in its place for it */
            if (!hook->in_program) fail(line, "a library holds words only: write this in a program, or in a word");
            List *main = &hook->program->main;
            if (!main->length || main->at[main->length - 1] != hook->line) push(main, hook->line);
        }
        return;
    }
    for (size_t f = 0; f < sizeof word_facts / sizeof *word_facts; f++) {
        const WordFact *known = &word_facts[f];
        if (strcmp(fact, known->name)) continue;
        void *at = (char *)hook->word + known->at;
        if (known->is == A_TRUTH && !adding) *(bool *)at = yes;
        else if (known->is == A_NAME && !adding) *(const char **)at = copy(value, strlen(value));
        else if (known->is == NAMES) {
            if (!adding) *(List *)at = (List){0};
            char *words = copy(value, strlen(value)), *rest;
            for (char *one = strtok_r(words, " ", &rest); one; one = strtok_r(NULL, " ", &rest)) push(at, one);
        } else break;
        if (at == &hook->word->signs && hook->word->signs.length % 2) fail(line, "`signs` takes a sign and what its place is called: `add \"ⁿ N\" to WORD[\"signs\"]`");
        return;
    }
    if (!adding && set_fact(hook->word, fact, value)) return;
    for (size_t f = 0; f < sizeof word_facts / sizeof *word_facts; f++)
        if (!strcmp(fact, word_facts[f].name)) fail(line, "`%s` is one value: write `WORD[\"%s\"] is ...`, not `add`", fact, fact);
    if (!strcmp(fact, "c name") || !strcmp(fact, "reads")) fail(line, "a word has no fact `%s` that can be set to `%s`", fact, value);
    keep_fact(&hook->word->facts, fact, value, line); /* for the language that reads the program's lines */
}
/* The lines a hook wrote are read as if written in the place of the line it was for, and see the words of the hook's file too */
static void each_line(List *lines, Source *source, int number, Source *words_of) {
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        line->source = source, line->number = number, line->words_of = line->also = words_of;
        each_line(&line->below, source, number, words_of);
    }
}
/* LINE of a hook with NAME written as VALUE, what it took. A text that a text of the hook cannot hold, as it has quotes in it,
 * is asked of TABLE there: `"NAME"` is TABLE["took"]["NAME"] */
static Line *with_taken(const Line *line, const char *name, const char *value, const char *table) {
    Line *made = take(sizeof *made);
    *made = *line, made->below = (List){0};
    Text text = {0};
    add(&text, "%s", "");
    const char *asked = form("%s[\"took\"][\"%s\"]", table, name);
    for (const char *s = line->text, *end; *s; s = end) {
        bool quoted = *s == '"';
        end = s + 1 + strcspn(s + 1, "\"");
        if (quoted && *end) end++;
        const char *part = copy(s, end - s), *filled = replaced(part, name, value);
        if (!quoted || !strchr(value, '"') || !strcmp(part, filled)) { add(&text, "%s", filled); continue; }
        if (strcmp(part, form("\"%s\"", name))) fail(line, "what `%s` took has a text in it, `%s`, so it is a text of its own here: `\"%s\"`, joined to the rest", name, value, name);
        add(&text, "%s", asked);
    }
    made->text = text.at;
    for (size_t i = 0; i < line->below.length; i++) push(&made->below, with_taken(line->below.at[i], name, value, table));
    return made;
}
/* the lines the hook SLOT wrote, to be read in the place of its line */
static void in_its_place(Loading *loading, const Slot *slot, Hook *hook) {
    Text text = {0};
    for (size_t i = 0; i < hook->instead.length; i++) add(&text, "%s\n", (char *)hook->instead.at[i]);
    hook->replace = read_text(hook->line->file, text.at);
    if (!hook->replace.length) fail(hook->line, "the hook of `%s` wrote no lines", hook->line->text);
    each_line(&hook->replace, hook->line->source, hook->line->number, slot->code->source);
    if (hook->line->within) set_within(&hook->replace, hook->line->within);
    if (loading->written++ > 1000) fail(hook->line, "`%s` writes lines that say it again, without end", hook->line->text);
}
/* A hook in def-phrase: NAME is the table of the word being made, or of a statement's line, and
 * the names in capitals of `words` are what they took. What it adds to NAME["instead"] are lines read in the place of its line.
 * Lines that only set facts the kernel does itself, so the words a
 * library is written with can be declared so; anything else runs while compiling, in a file that
 * uses the kernel. */
static void run_def_hook(Loading *loading, Slot *slot, Hook *hook) {
    const List *lines = &slot->code->below;
    const char *fact, *value;
    bool adding, plain = true;
    for (size_t i = 0; i < lines->length; i++) plain = plain && fact_said(lines->at[i], slot->name, slot->arguments, hook->args, &fact, &adding);
    if (plain) {
        for (size_t i = 0; i < lines->length; i++)
            value = fact_said(lines->at[i], slot->name, slot->arguments, hook->args, &fact, &adding), set_said(hook, lines->at[i], fact, value, adding);
        if (hook->instead.length) in_its_place(loading, slot, hook);
        return;
    }
    const char *kernel = slot->code->source->kernel;
    if (!kernel) fail(slot->code, "a hook that does more than set facts runs while compiling: its file needs the resource `kernel`");
    const char *table = form("%s[\"definition\"]", kernel);
    List body = {0};
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        for (int n = 0; n < 8; n++)
            if (slot->arguments[n] && hook->args[n]) line = with_taken(line, slot->arguments[n], hook->args[n], table);
        push(&body, with_value(line, 0, slot->name, table));
    }
    /* a statement's line is told as a word is, one with no phrase */
    Word *word = hook->word ? hook->word : take(sizeof *word);
    Line *before = word->line;
    if (!hook->word) word->language = "", word->reads = BODY_NONE;
    if (!before) word->line = hook->line;
    loading->hook = hook, loading->took = slot->arguments;
    run_self(loading, hook->line, body, word);
    loading->hook = NULL, word->line = before;
    for (size_t i = 0; i < word->instead.length; i++) push(&hook->instead, word->instead.at[i]);
    if (hook->instead.length) in_its_place(loading, slot, hook);
    else if (!hook->word) fail(hook->line, "the hook of `%s` wrote no lines: it adds them to `%s[\"instead\"]`", hook->line->text, slot->name);
}
/* the lines of a word's body, or under a line of the program, with those that statements write in the place of their own */
static void written_out(Loading *loading, List *lines, const Line *header) {
    if (!loading->writers) return;
    for (size_t i = 0; i < lines->length; i++) {
        Line *line = lines->at[i];
        if (!line->also) line->also = header->also;
        if (!line->words_of) line->words_of = header->words_of;
        Hook hook = {.program = loading->program, .line = line, .before = loading->last};
        Entry *statement = written_by(loading, line, "statement", line, &hook);
        if (!statement || !statement->writes) { written_out(loading, &line->below, line); continue; }
        run(loading, statement->line, &hook);
        *lines = spliced(*lines, i--, hook.replace);
    }
}

/* the text of LINES and the lines below them, one after another */
static void written_lines(Text *out, const List *lines) {
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        add(out, "%s\n", line->text);
        written_lines(out, &line->below);
    }
}
/* A word of C says under its proofs what it `answers`: what the compiler may work out itself, and writes in place of its C */
static bool is_answers(const Line *line) { return !strncmp(line->text, "answers ", 8); }
static void read_answers(Word *word, const Line *line) {
    static const struct { const char *name; unsigned kind; } asked[] = {{"nothing", NOTHING}, {"bool", BOOL}, {"int", INT}, {"float", FLOAT}, {"text", TEXT}, {"list", LIST | AS_READ}, {"table", TABLE}};
    static const char *signs[] = {"+", "-", "*", "/", "%", "<", "<=", ">", ">="};
    Tokens tokens = tokens_of(line, line->text);
    const char *first = tokens.at[1].text, *sign = NULL;
    if (word->as_c || word->answers) fail(line, "a word `answers` one thing");
    for (size_t k = 0; k < sizeof signs / sizeof *signs; k++)
        if (tokens.length == 2 && !strcmp(first, signs[k])) sign = signs[k];
    if (sign) {
        if (word->takes != 2) fail(line, "`answers %s` does not fit this phrase", first);
        word->as_c = sign;
        if (*sign == '+' || *sign == '-') word->adds = *sign;
    } else {
        word->answers = !strcmp(first, "and") ? ASKS_AND : !strcmp(first, "or") ? ASKS_OR : !strcmp(first, "not") ? ASKS_NOT : ASKS_KIND;
        if (word->takes != (word->answers == ASKS_AND || word->answers == ASKS_OR ? 2 : 1)) fail(line, "`answers %s` does not fit this phrase", first);
        for (int t = 1; word->answers == ASKS_KIND && t < tokens.length; t += 2) {
            unsigned kind = 0;
            for (size_t k = 0; k < sizeof asked / sizeof *asked; k++)
                if (!strcmp(tokens.at[t].text, asked[k].name)) kind = asked[k].kind;
            if (!kind || (t + 1 < tokens.length && strcmp(tokens.at[t + 1].text, "or"))) fail(line, "`answers` names kinds with `or` between, or `and`, `or`, `not`, or a sign of C as `+` or `<`");
            word->asks |= kind;
        }
    }
    bool number = sign && strchr("+-*/%", *sign);
    for (size_t v = 0; v < word->versions.length; v++) { /* its C says something else: it is not compiled */
        const Version *version = word->versions.at[v];
        Kinds kinds = version->gives ? BASE(gives(version)) : 0;
        if (!kinds || kinds & ~(number ? INT | FLOAT : BOOL))
            fail(line, "`answers %s` is %s, and the C of line %d gives %s", first, number ? "a number" : "a yes or a no: `gives bool`", version->line->number, version->gives ? version->gives : "nothing");
    }
}
/* The lines below a word of C: a `given` line for each version, with the kinds of its arguments and
 * `gives` the kinds it makes */
static void read_versions(const Program *program, Word *word) {
    static const char *kinds[] = {"value", "int", "float", "text", "list", "table", "range", "stream", "bool", "nothing"};
    for (size_t i = 0; i < word->line->below.length; i++) {
        Line *line = word->line->below.at[i];
        Tokens tokens = tokens_of(line, line->text);
        if (is_answers(line)) fail(line, "what a word `answers` is a promise of its C: it goes under its `%s`", title_of(program));
        if (!tokens.length || strcmp(tokens.at[0].text, "given")) fail(line, "a C body is made of `given` lines");
        Version *version = take(sizeof *version);
        version->line = line;
        int t = 1, taken = 0;
        unsigned keeps = 0;
        unsigned blocks = block_places(word);
        while (taken < word->takes && blocks & 1u << taken) taken++; /* a block has no kind */
        while (t < tokens.length && strcmp(tokens.at[t].text, "gives")) {
            const char *kind = tokens.at[t++].text;
            if (!strcmp(kind, ",")) continue;
            if (!strcmp(kind, "nothing") && !word->takes) continue;
            if (!strcmp(kind, "list") && t + 1 < tokens.length && !strcmp(tokens.at[t].text, "of")) { /* a list of one kind, left as one */
                const char *item = tokens.at[t + 1].text;
                if (strcmp(item, "int") && strcmp(item, "float") && strcmp(item, "text") && strcmp(item, "bool")) fail(line, "a list is of int, float, text or bool");
                kind = form("list of %s", item), t += 2;
            }
            bool known = !strncmp(kind, "list of ", 8);
            for (int k = 0; k < 8; k++) known |= !strcmp(kind, kinds[k]); /* value, int, float, text, list, table, range, stream */
            known |= taken < word->takes && (later_places(word) & 1u << taken || decides_place(word) == taken) && !strcmp(kind, "bool"); /* a question */
            known |= taken < word->takes && later_places(word) & 1u << taken && !strcmp(kind, "nothing"); /* a step, run where the C puts it */
            if (!known || taken >= word->takes) fail(line, "`given` lists one kind for each argument, in order");
            if (t < tokens.length && !strcmp(tokens.at[t].text, "kept")) { /* the C takes the value over */
                t++;
                if (!strcmp(kind, "int") || !strcmp(kind, "float") || !strcmp(kind, "bool") || !strcmp(kind, "nothing") || later_places(word) & 1u << taken)
                    fail(line, "`kept` follows a kind that is not a plain number or truth, in a place worked out before the word runs");
                keeps |= 1u << taken;
            }
            version->given[taken++] = kind;
            while (taken < word->takes && blocks & 1u << taken) taken++;
        }
        if (taken != word->takes) fail(line, "`given` lists one kind for each argument, in order");
        for (; t < tokens.length; t += 2) { /* gives KIND, or gives KIND or KIND ..., or the later places it gives */
            if (t + 1 >= tokens.length || ((version->gives || version->gives_places) && strcmp(tokens.at[t].text, "or"))) fail(line, "`gives` names a kind, or kinds with `or` between");
            const char *found = NULL;
            for (size_t k = 0; k < sizeof kinds / sizeof *kinds; k++)
                if (!strcmp(tokens.at[t + 1].text, kinds[k])) found = kinds[k];
            for (int n = 0; !found && n < word->takes; n++)
                if (later_places(word) & ~blocks & 1u << n && !strcmp(tokens.at[t + 1].text, word->names[n])) version->gives_places |= 1u << n;
            if (version->gives_places && !found) continue;
            if (!found) fail(line, "unknown kind %s", tokens.at[t + 1].text);
            push(&version->among, (void *)found);
            version->gives = version->among.length > 1 ? "value" : found;
        }
        if (version->gives && !strcmp(version->gives, "nothing")) version->gives = NULL;
        if (word->versions.length && keeps != word->keeps) fail(line, "every `given` line keeps the same places: `kept` after each, or after none");
        word->keeps = keeps;
        push(&word->versions, version);
    }
    if (!word->versions.length) fail(word->line, "a C body needs a `given` line");
    List proofs = word->proofs;
    word->proofs = (List){0};
    for (size_t i = 0; i < proofs.length; i++) {
        Line *line = proofs.at[i];
        if (is_answers(line)) read_answers(word, line), word->answered = line;
        else push(&word->proofs, line);
    }
    for (size_t v = 0; v < word->versions.length; v++) { /* ADD(PLACE) */
        Version *version = word->versions.at[v];
        Text code = {0};
        body_text(&code, &version->line->below, 0);
        for (int n = 0; code.at && n < word->takes; n++)
            if (later_places(word) & ~block_places(word) & 1u << n && strstr(code.at, form("ADD(%s)", word->names[n]))) version->adds = n + 1;
        if (version->adds && (!version->gives || strcmp(version->gives, "list"))) fail(version->line, "ADD(PLACE) puts a value in the list the word gives: `gives list`");
    }
    word->set_from = -1;
    word->sets_first = true;
    for (size_t v = 0; v < word->versions.length; v++) {
        Text code = {0};
        written_lines(&code, &((Version *)word->versions.at[v])->line->below);
        const char *first = code.at ? code.at + strspn(code.at, " \t\n") : "";
        word->sets_first &= !strncmp(first, "SET(", 4);
        Version *version = word->versions.at[v];
        for (const char *line = code.at, *before = NULL; line && *line; before = line, line = strchr(line, '\n') ? strchr(line, '\n') + 1 : NULL) {
            size_t indent = strspn(line, " "), length = strcspn(line + indent, " \n");
            if (!before || strspn(before, " ") != indent || strncmp(before + indent, "SET(", 4)) continue;
            for (int p = 0; p < word->takes; p++) /* a block place's line, the block alone on it */
                if (block_places(word) & 1u << p && strlen(word->names[p]) == length && !strncmp(line + indent, word->names[p], length) && line[indent + length] != ' ')
                    version->set_before |= 1u << p;
        }
        for (const char *at = code.at ? strstr(code.at, "SET(") : NULL; at; at = strstr(at + 1, "SET(")) {
            if (at > code.at && (isalnum((unsigned char)at[-1]) || at[-1] == '_')) continue;
            const char *comma = strchr(at, ','), *close = comma ? strchr(comma, ')') : NULL;
            if (!close) continue;
            const char *name = at + 4;
            while (*name == ' ') name++;
            size_t long_as = strcspn(name, " ,");
            for (int p = 0; p < word->takes; p++) /* SET(NAME, ...): the place that has its name */
                if (strlen(word->names[p]) == long_as && !strncmp(name, word->names[p], long_as)) word->sets_name = p + 1;
            const char *from = comma + 1;
            while (*from == ' ') from++;
            for (int p = 0; p < word->takes; p++) /* SET(NAME, PLACE): the name gets what the place has */
                if (p != word->sets_name - 1 && strlen(word->names[p]) == (size_t)(close - from) && !strncmp(from, word->names[p], close - from)) word->set_from = p;
        }
        if (!word->sets_name) continue;
        /* the name, written as a whole word but not as SET(NAME or SETS(NAME */
        const char *named = word->names[word->sets_name - 1];
        size_t length = strlen(named);
        for (const char *at = code.at ? strstr(code.at, named) : NULL; at; at = strstr(at + 1, named)) {
            if ((at > code.at && (isalnum((unsigned char)at[-1]) || at[-1] == '_')) || isalnum((unsigned char)at[length]) || at[length] == '_') continue;
            const char *before = at;
            while (before > code.at && before[-1] == ' ') before--;
            bool in_set = before > code.at && before[-1] == '(' && ((before - 1 - code.at >= 3 && !strncmp(before - 4, "SET", 3)) || (before - 1 - code.at >= 4 && !strncmp(before - 5, "SETS", 4)));
            if (!in_set) word->reads_name = true;
        }
    }
}

/* The lines a language's `hook body WORD` wrote are the word's body. */
static void translate_body(Word *word, const Entry *language) {
    Text text = {0};
    for (size_t i = 0; i < word->said.length; i++) add(&text, "%s\n", (char *)word->said.at[i]);
    List lines = read_text(word->line->file, text.length ? text.at : "");
    if (!lines.length) fail(word->line, "the language `%s` wrote no lines for this body", language->name);
    each_line(&lines, word->line->source, word->line->number, language->home);
    if (word->within) set_within(&lines, word);
    word->line->below = lines;
}
/* `resources`, a line of its own with a name on each line under it, is what the file uses. It is read
 * before the other lines wherever it stands, so a page can end with it. */
static List resources_of(List *lines) {
    List named = {0}, rest = {0};
    for (size_t i = 0; i < lines->length; i++) {
        const Line *line = lines->at[i];
        if (strcmp(line->text, "resources")) { push(&rest, lines->at[i]); continue; }
        if (!line->below.length) fail(line, "nothing is under `resources`: write what the file uses there, a name on each line, like `shapes` for shapes.def");
        if (line->about && line->about < line->below.length) fail(line->below.at[line->about], "this indentation matches no line above");
        for (size_t b = 0; b < line->below.length; b++) {
            const Line *one = line->below.at[b];
            const char *name;
            if (starts(one->text, "use", &name)) fail(one, "a line under `resources` is only the name: `%s`", name);
            if (one->below.length) fail(one->below.at[0], "a line under `resources` is one name, with nothing under it");
            push(&named, line->below.at[b]);
        }
    }
    *lines = rest;
    return named;
}
/* `use NAME`, as it was written before there was `resources` */
static void no_use(const Line *line, bool is_program) {
    const char *name;
    if (!starts(line->text, "use", &name) || (is_program && !strchr(copy(name, strcspn(name, " ")), '/') && !strstr(name, " from "))) return;
    fail(line, "what a file uses is under `resources`, at its end: a line `resources`, and `%s` indented under it", name);
}
typedef struct { Word *word; Entry *language; Word *before; } Unwritten;
/* what is left of a word once its phrases are known: its body, and who reads it */
static void finish(Loading *loading, Word *word, Entry *language, Hook *hook, bool body) {
    const Line *line = word->line;
    if (body) all_used(loading, word), run(loading, language->body, hook);
    if (word->translated) translate_body(word, language);
    if (word->does == CCODE) c_names_apart(word);
    if (word->reads == BODY_WORDS) { /* the language `reads` names, one the language's file sees; else its own reader; else the one that reads the file's lines */
        Entry *reader = word->reader ? NULL : language->read ? language : reader_of(loading, line->source), *unseen = NULL;
        Line from = {0};
        from.source = language->home;
        for (size_t e = 0; word->reader && e < loading->entries.length; e++) {
            Entry *named = loading->entries.at[e];
            if (strcmp(named->kind, "language") || !named->read || strcmp(named->name, word->reader)) continue;
            if (reaches(named, &from)) reader = named;
            else unseen = named;
        }
        if (word->reader && (!reader || strcmp(reader->name, word->reader)) && unseen) {
            const char *needed = use_file(language->home->path, unseen->home->path), *slash = strrchr(language->home->path, '/');
            if (language->home == line->source) fail(line, "this file does not see the language `%s` that reads the body: it needs the resource `%s`", word->reader, needed);
            fail(line, "%s, where `%s` is written, does not see the language `%s` that reads the body: it needs the resource `%s`", slash ? slash + 1 : language->home->path, language->name, word->reader, needed);
        }
        if (word->reader && (!reader || strcmp(reader->name, word->reader))) fail(line, "there is no language `%s` that reads a body: one with `hook read`", word->reader);
        if (!reader || !reader->read) fail(line, "no language reads the body of this word: name one with `reads`, like WORD[\"reads\"] is \"def\"");
        word->read = function_of(loading, reader->read), word->done = function_of(loading, language->done ? language->done : reader->done);
    }
    if (word->reads == BODY_VERSIONS && !word->versions.length) read_versions(loading->program, word); /* the kernel reads C versions itself, and those a hook wrote */
    word->unwritten = false;
}
static Source *load_file(Loading *loading, const char *path, bool is_program) {
    const char *whole = real_path(path); /* one file, however it is reached */
    for (size_t i = 0; i < loading->loaded.length; i++)
        if (!strcmp(((Source *)loading->loaded.at[i])->path, whole ? whole : path)) return loading->loaded.at[i];
    Source *source = take(sizeof *source);
    source->path = whole ? whole : path;
    push(&loading->loaded, source);
    List lines = read_file(path);
    set_source(&lines, source);
    List resources = resources_of(&lines);
    for (size_t i = 0; i < resources.length; i++) {
        const Line *line = source->using = resources.at[i];
        use(loading, resources.at[i], line->text);
    }
    source->using = NULL;
    for (size_t i = 0; lines.length && i < loading->entries.length; i++) { /* a language the file uses may lay out its lines first */
        Entry *entry = loading->entries.at[i];
        if (!entry->page || !uses(source, entry->home)) continue;
        Hook hook = {.program = loading->program, .line = lines.at[0], .lines = &lines, .in_program = is_program};
        run(loading, entry->page, &hook);
    }
    Word *open = NULL; /* phrases waiting for the body they share */
    Entry *open_language = NULL;
    Program *program = loading->program;
    List waiting = {0}; /* `self[...]` lines one after another run together */
    List unwritten = {0}; /* words whose bodies def-phrase writes */
    for (size_t i = 0; i < lines.length; i++) {
        Line *line = lines.at[i];
        const char *text = line->text, *rest;
        if (reaching(text, line->source->kernel) == text) { push(&waiting, line); continue; }
        if (waiting.length) run_self(loading, waiting.at[0], waiting, NULL), waiting = (List){0};
        if (line->about && line->about < line->below.length && !begins_word(loading, line)) fail(line->below.at[line->about], "this indentation matches no line above");
        if (declared(loading, line)) { if (open) no_body(open), open = NULL; continue; }
        List in_words = {0};
        for (;;) {
            const char *after;
            Word *spoken = modifier_word(loading->program, line, text, &rest);
            if (!spoken || !entry_of(loading, line, "language", rest, &after)) break;
            push(&in_words, spoken);
            text = rest;
        }
        Entry *language = entry_of(loading, line, "language", text, &rest);
        if (!language) { /* a definition of a file that does not use what it is written with */
            const char *after;
            Entry *other = entry_of(loading, NULL, "language", line->text, &after);
            if (other && !reaches(other, line)) unused(line, other);
        }
        Hook hook = {.program = program, .line = line, .before = loading->last, .in_program = is_program};
        if (!language) {
            if (open) no_body(open), open = NULL;
            if (in_words.length) fail(line, "a word was expected here");
            Entry *statement = written_by(loading, line, "statement", line, &hook);
            if (!statement && !is_program) {
                Entry *hidden = written_by(loading, NULL, "statement", line, &hook);
                if (hidden) unused(line, hidden);
            }
            if (statement) run(loading, statement->line, &hook), run(loading, statement->does, &hook);
            if (statement && !hook.declined) {
                for (size_t made = 0; made < hook.replace.length; made++) ((Line *)hook.replace.at[made])->also = statement->home;
                if (hook.replace.length) { lines = spliced(lines, i, hook.replace), i--; }
            } else if (no_use(line, is_program), is_program) written_out(loading, &line->below, line), push(&program->main, line);
            else if (!strncmp(text, "self[", 5) || !strncmp(text, "kernel[", 7)) fail(line, "to reach the kernel, write `kernel as NAME` under `resources`");
            else fail(line, "a library holds words only");
            continue;
        }
        if (*rest == '[') {
            size_t length = strcspn(rest, "]"), first = strcspn(rest, ",]");
            const char *phrase = rest + length + (rest[length] != 0);
            while (*phrase == ' ') phrase++;
            fail(line, "what is said of a word goes right under it, further in than its body: `%.*s %s`, and `%.*s` on the next line", (int)(rest - text), text, phrase, first ? (int)first - 1 : 0, rest + 1);
        }
        if (open && comment_under(open->line->file, open->line->number)) no_body(open), open = NULL; /* a comment under it is its body, still to write */
        Word *word = open;
        if (open) {
            if (open_language != language) fail(line, "these phrases cannot share a body");
        } else {
            word = take(sizeof *word);
            hook.word = word, hook.phrase = rest;
            run(loading, language->define, &hook), run(loading, language->does, &hook);
            size_t under = i; /* the line the body is under: words in a row share it */
            bool has_body = word->reads != BODY_NONE;
            while (has_body && !((Line *)lines.at[under])->below.length && under + 1 < lines.length && begins_word(loading, lines.at[under + 1])) under++;
            Parts parts = parts_of(loading, lines.at[under], has_body, &hook);
            if (has_body && ((Line *)lines.at[under])->below.length && !parts.body.length) { /* only a comment is under what is said of it */
                if (!bodies_to_write) fail(lines.at[under], "the body of `%s` is only a comment: its lines are still to write, under the comment that says what they do", ((Line *)lines.at[under])->text);
                i = under;
                continue;
            }
            bool replaced_line = false;
            for (size_t f = 0; f < parts.flags.length && !replaced_line; f++) {
                Line *written = parts.flags.at[f];
                Entry *flag = written_by(loading, written, "flag", written, &hook);
                hook.line = i == under ? without_flag(line, written) : line; /* a flag may repeat or change the rest of it */
                run(loading, flag->define, &hook), run(loading, flag->does, &hook);
                hook.line = line;
                memset(hook.args, 0, sizeof hook.args);
                for (size_t made = 0; made < hook.replace.length; made++) ((Line *)hook.replace.at[made])->also = flag->home;
                if (!hook.replace.length) continue;
                if (i != under) fail(written, "`%s` makes other words of this one, so the body goes right under `%s`, and no other word shares it", written->text, line->text);
                lines = spliced(lines, i, hook.replace), i--, replaced_line = true;
            }
            if (replaced_line) continue;
            word->flags = parts.flags, word->needs = parts.needs, word->titled = parts.titled;
            const List *proofs = titled(word, PROOFS);
            if (proofs) word->proofs = *proofs;
            Line *own = take(sizeof *own); /* the lines of the body alone */
            *own = *(Line *)lines.at[under], own->below = parts.body, own->about = 0;
            word->within = own->within, loading->written = 0;
            written_out(loading, &own->below, own);
            List nested = nested_out(word, &own->below), last = {0};
            if (nested.length && !own->below.length) fail(own, "`%s` has only words in its body, and no sentence that says what it does", own->text);
            if (nested.length || word->within) {
                for (size_t t = 0; t < parts.titled.length; t++) set_within(&((Titled *)parts.titled.at[t])->lines, word);
                set_within(&parts.needs, word), set_within(&own->below, word), set_within(&nested, word);
            }
            push(&last, own);
            for (size_t n = 0; n < nested.length; n++) push(&last, nested.at[n]);
            lines = spliced(lines, under, last);
            if (i == under) line = hook.line = own;
            word->language = language->name;
            for (size_t m = 0; m < in_words.length; m++) {
                Word *modifier = in_words.at[m];
                List body = {0};
                const char *table = form("%s[\"definition\"]", modifier->line->source->kernel);
                for (size_t k = 0; k < modifier->line->below.length; k++) push(&body, hook_substitute(modifier->line->below.at[k], 0, modifier->names[0], table));
                run_self(loading, line, body, word);
            }
            rest = hook.phrase;
            open_language = language;
        }
        add_pattern(word, line, rest);
        marks_right(word, line);
        push(&word->headers, line);
        word->line = line;
        bool body = word->reads != BODY_NONE;
        if (body && !line->below.length) { open = word; continue; }
        if (!body && line->below.length) fail(line, "a word of the kernel has no body");
        open = NULL;
        add_around(loading, word, language);
        hook.word = word, hook.line = line;
        hook.before = loading->last;
        /* what def-phrase writes a body may ask for every word of the file: it runs when they are all known */
        word->unwritten = body && language->body && language->body->name;
        if (word->unwritten) {
            Unwritten *later = take(sizeof *later);
            *later = (Unwritten){word, language, loading->last};
            push(&unwritten, later);
        } else finish(loading, word, language, &hook, body);
        word->number = program->words.length;
        push(&program->words, word);
        program->version++;
        loading->last = word;
    }
    if (waiting.length) run_self(loading, waiting.at[0], waiting, NULL);
    if (open) no_body(open);
    Word *last = loading->last;
    for (size_t i = 0; i < unwritten.length; i++) {
        const Unwritten *one = unwritten.at[i];
        Hook hook = {.program = program, .line = one->word->line, .word = one->word, .before = one->before, .in_program = is_program};
        loading->last = one->before;
        finish(loading, one->word, one->language, &hook, true);
    }
    loading->last = last;
    source->read = true;
    return source;
}

void list_words(Program *program, bool tabbed) {
    Line asking = {0};
    asking.source = program->top;
    for (size_t i = 0; i < program->words.length; i++) {
        Word *word = program->words.at[i];
        if (!sees(&asking, word)) continue;
        for (size_t k = 0; k < word->patterns.length; k++) {
            const Line *header = word->headers.at[k];
            const char *phrase = phrase_of(word, word->patterns.at[k]);
            if (tabbed) printf("%s\t%s\t%d\n", phrase, header->source->path, header->number);
            else {
                const char *slash = strrchr(header->source->path, '/');
                printf("%-44s %s:%d\n", phrase, slash ? slash + 1 : header->source->path, header->number);
            }
        }
    }
}

Program *load_all(void) {
    Loading loading = {.program = take(sizeof(Program)), .app = "", .app_folder = ""};
    loading.program->state = loading.program->told = "";
    List packages = package_list();
    for (size_t p = 1; p < packages.length; p++) {
        const char *folder = ((Package *)packages.at[p])->folder;
        List names = names_in(folder);
        for (size_t i = 0; i <= names.length; i++) { /* the folder itself, then each folder in it */
            const char *name = i ? names.at[i - 1] : NULL;
            if (name && *name == '.') continue;
            List files = files_in(name ? form("%s/%s", folder, name) : folder);
            for (size_t f = 0; f < files.length; f++) load_file(&loading, files.at[f], false);
        }
    }
    return loading.program;
}

_Noreturn void no_reader(const Line *line) {
    Program *all = load_all();
    for (size_t i = 0; i < all->declared.length; i++) {
        const Declared *known = all->declared.at[i];
        if (!known->reads_lines) continue;
        const char *needed = form("the resource `%s`", use_file(line->file, known->home->path)), *more = more_uses(line->file, line->number, needed);
        fail(line, "cannot read this sentence without %s, whose language `%s` reads a program's lines%s%s", needed, known->name, *more ? "; the file also needs " : "", more);
    }
    fail(line, "no language reads these lines: no library has one with `hook lines`");
}

Program *load(const char *file, const char *app) {
    use_packages(app_folder(file));
    Loading loading = {.program = take(sizeof(Program)), .app = app, .app_folder = app_folder(file)};
    loading.program->app = app;
    loading.program->state = loading.program->told = "";
    loading.program->top = load_file(&loading, file, true);
    one_meaning(loading.program);
    lines_reader(&loading, loading.program->top);
    if (bodies_to_write) commands_of(&loading); /* a command of a language was asked for */
    loading.program->state = state_of(&loading, ((Source *)loading.loaded.at[0]), NULL);
    return loading.program;
}
