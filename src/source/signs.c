/* Signs: what a def writes right beside a place in capitals, like the `²` of `NUMBER²` and the `√` of `√NUMBER`. The lines of a file that
 * sees the word take the sign apart from what it stands beside, as the def does: `x²` is `x` and `²` there, and a name of its own
 * anywhere else. */
#include "signs.h"
#include "letters.h"

static List signs; /* of Sign: those of every file */

/* ---- signs */
static bool is_same_sign(const Sign *a, const Sign *b) { return a->home == b->home && a->before == b->before && same(a->text, b->text) && same(a->place, b->place); }
void add_sign(const Sign *sign) {
    each(const Sign, had, &signs) if (is_same_sign(had, sign)) return;
    Sign *kept = take(sizeof *kept);
    *kept = *sign;
    push(&signs, kept);
}
static bool seen_by(const Line *line, const Source *home) {
    if (line->sees_all || line->source == home) return true;
    return (line->source && has_item(&line->source->uses, home)) || (line->words_of && has_item(&line->words_of->uses, home));
}
/* the longest sign at the start of the LENGTH letters at S, or at their end; with a NULL line, of any file */
const Sign *sign_beside(const Line *line, const char *s, size_t length, bool before) {
    const Sign *found = NULL;
    size_t longest = 0;
    each(const Sign, sign, &signs) {
        size_t its = strlen(sign->text);
        if (sign->before != before || its > length || its <= longest) continue;
        bool is_there = !memcmp(before ? s : s + length - its, sign->text, its);
        if (is_there && (!line || seen_by(line, sign->home))) found = sign, longest = its;
    }
    return found;
}
/* whether LINES say the place called NAME by the sign that is it: `ⁿ`, after `ⁿ is N` */
static bool line_says_by_sign(const Line *line, const char *name) {
    each(const Sign, sign, &signs) if (same(sign->place, name) && strstr(line->text, sign->text) && seen_by(line, sign->home)) return true;
    return said_by_sign(&line->below, name);
}
bool said_by_sign(const List *lines, const char *name) {
    each(const Line, line, lines) if (line_says_by_sign(line, name)) return true;
    return false;
}

/* ---- names with a sign in them
 * A name a file sets is that name wherever the file says it, whatever signs are in it: `φβ` where `β` is a sign, `x²`, or `√` alone. */
typedef struct { const Source *home; const char *name; size_t length; const Line *line; } Spelled;
static List spelled; /* of Spelled */
static const Spelled *spelled_in(const Source *home, const char *name, size_t length) {
    each(const Spelled, one, &spelled) if (one->home == home && one->length == length && !memcmp(one->name, name, length)) return one;
    return NULL;
}
const Line *name_line(const Source *home, const char *name) {
    const Spelled *one = spelled_in(home, name, strlen(name));
    return one ? one->line : NULL;
}
void keep_name(const Source *home, const char *name, const Line *line) {
    size_t length = strlen(name);
    if (spelled_in(home, name, length)) return;
    Spelled *one = take(sizeof *one);
    *one = (Spelled){home, name, length, line};
    push(&spelled, one);
}
static bool is_taken_apart(const Line *line, const char *s, size_t length) {
    return line->taken_apart && strlen(line->taken_apart) == length && !memcmp(line->taken_apart, s, length);
}
/* a name that is a sign too is the sign right against a value in brackets or a number: `√(x + 1)`, `(x + 1)²` */
static bool is_against_value(const char *text, const char *s, size_t length) {
    const Sign *before = s[length] == '(' ? sign_beside(NULL, s, length, true) : NULL;
    if (before && strlen(before->text) == length) return true;
    bool value_before = s > text && (s[-1] == ')' || s[-1] == ']' || is_digit(s[-1]));
    const Sign *after = value_before ? sign_beside(NULL, s, length, false) : NULL;
    return after && strlen(after->text) == length;
}
bool is_name_here(const Line *line, const char *text, const char *s, size_t length) {
    return spelled.length && !is_taken_apart(line, s, length) && spelled_in(line->source, s, length) && !is_against_value(text, s, length);
}
void signs_remember(void) { remember(&signs, sizeof signs), remember(&spelled, sizeof spelled); }
