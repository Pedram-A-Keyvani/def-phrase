/* Numbers that are written, or worked out of such: with nothing unknown in it, a phrase is opened and worked out. A word is one of the
 * signs of C by its `as_c`. */
#include <stdint.h>
#include <stdlib.h>
#include "numbers.h"

/* ---- the signs of C */
#define EXACT 9007199254740992.0 /* whole numbers up to it are all told apart */
static bool is_whole(double n) { return n >= -EXACT && n <= EXACT && n == (double)(int64_t)n; }
bool worked_out(const char *sign, double a, double b, double *out) {
    bool or_same = sign[1] == '=';
    switch (*sign) {
    case '+': return *out = a + b, true;
    case '-': return *out = a - b, true;
    case '*': return *out = a * b, true;
    case '/': return b != 0 && (*out = a / b, true);
    case '%': return b != 0 && is_whole(a) && is_whole(b) && (*out = (double)((int64_t)a % (int64_t)b), true);
    case '<': return *out = or_same ? a <= b : a < b, true;
    case '>': return *out = or_same ? a >= b : a > b, true;
    }
    return false;
}
bool compares(const Word *word) { return word->as_c && strchr("<>", *word->as_c); }
bool compared(const Word *word, double a, double b) {
    double is = 0;
    worked_out(word->as_c, a, b, &is);
    return is;
}

/* ---- a phrase of them */
enum { MOST_STEPS = 200 };
static int steps_left;
static bool worked_number(const Node *node, double *number);
static bool worked_two(const Node *node, double *a, double *b) { return worked_number(node->at[0], a) && worked_number(node->at[1], b); }
static bool worked_sign(const Node *node, double *number) {
    double a, b;
    if (node->length != 2 || !strchr("+-*<>", *node->word->as_c) || !worked_two(node, &a, &b)) return false;
    return is_whole(a) && is_whole(b) && worked_out(node->word->as_c, a, b, number);
}
static bool worked_def(const Node *node, double *number) {
    const Node *line = one_line(node->word);
    double unused;
    for (int p = 0; line && p < node->length; p++) if (!worked_number(node->at[p], &unused)) return false;
    return line && worked_number(filled_in(line, (const Node *const *)node->at, node->word->takes), number);
}
static bool worked_number(const Node *node, double *number) {
    if (node->what == INTEGER || node->what == REAL) return *number = strtod(node->text, NULL), true;
    if (!is_call(node) || --steps_left < 0) return false;
    double a, b;
    switch (node->word->answers) {
    case ASKS_NOT: return worked_number(node->at[0], &a) && (*number = !a, true);
    case ASKS_AND: return worked_two(node, &a, &b) && (*number = a && b, true);
    case ASKS_OR: return worked_two(node, &a, &b) && (*number = a || b, true);
    default: return node->word->as_c ? worked_sign(node, number) : worked_def(node, number);
    }
}
bool number_in(const Node *node, double *number) {
    steps_left = MOST_STEPS;
    return worked_number(node, number) && *number < EXACT && *number > -EXACT;
}
