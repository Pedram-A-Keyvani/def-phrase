/* Moves. A name's list or table is copied when another name, a list or a table keeps it: each holds its own. At the name's last read
 * the copy is not needed, so what keeps the value takes the name's own, and the name is unset.
 *
 * A read is the last when no line after it can read the name before a line sets it again. Lines under a word may run again, and lines
 * run in order: a word that ends ends the word it is in. A name a word's C reads after its lines, as `for each` reads its item, a
 * word's places, and shared names are never moved. */
#include "names.h"

/* ---- how often lines read a name */
static int reads_of(const List *lines, int n);
static int reads_in(const Node *node, int n) {
    if (!node) return 0;
    if (node->what == VARIABLE) return node->variable == n;
    int count = reads_of(&node->block, n);
    for (int i = 0; i < node->length; i++) {
        bool set_here = i == node->naming - 1, read_by_c = set_here && node->word->sets_name && node->word->reads_name;
        if (!set_here || read_by_c) count += reads_in(node->at[i], n);
    }
    return count;
}
static int reads_line(const Statement *line, int n) { return reads_in(line->node, n) + reads_of(&line->block, n); }
static int reads_of(const List *lines, int n) {
    int count = 0;
    each(const Statement, line, lines) count += reads_line(line, n);
    return count;
}

/* ---- names that are never moved */
static bool lines_read_by_c(const List *lines, int n);
static bool read_by_c(const Node *node, int n) {
    if (!node) return false;
    if (named_by(node) == n && node->word->sets_name && node->word->reads_name) return true;
    for (int i = 0; i < node->length; i++) if (read_by_c(node->at[i], n)) return true;
    return lines_read_by_c(&node->block, n);
}
static bool lines_read_by_c(const List *lines, int n) {
    each(const Statement, line, lines) if (read_by_c(line->node, n) || lines_read_by_c(&line->block, n)) return true;
    return false;
}
static bool never_moved(const Body *body, int n) {
    return n < body->scope.parameters || global_of(&body->scope, n) || lines_read_by_c(&body->lines, n);
}

/* ---- the last read */
/* whether the line sets the name, all of it run, and does not read it */
static bool sets_again(const Statement *line, int n) {
    const Node *node = line->node;
    if (!node || named_by(node) != n || line->block.length) return false;
    const Word *word = node->word;
    if (later_places(word) || block_places(word) || word->reads_name) return false;
    if (word->sets_name && word->set_from < 0) return false;
    return !reads_in(node, n);
}
typedef enum { NEITHER, SETS_IT, READS_IT } Does_first;
static Does_first first_of(const List *lines, size_t from, size_t to, int n) {
    for (size_t i = from; i < to; i++) {
        if (sets_again(lines->at[i], n)) return SETS_IT;
        if (reads_line(lines->at[i], n)) return READS_IT;
    }
    return NEITHER;
}
/* where a line is: the lines it is among, and so on out to the word's own */
enum { DEEPEST = 64 };
typedef struct { List *lines; size_t at; const Statement *under; /* the line they are under, or NULL */ } Level;

static bool is_last(const Level *path, int depth, int n) {
    for (int level = depth; level >= 0; level--) {
        const List *lines = path[level].lines;
        const Statement *under = path[level].under;
        Does_first after = first_of(lines, path[level].at + 1, lines->length, n);
        if (after != NEITHER) return after == SETS_IT;
        if (!under) return true; /* the word's own lines end */
        Does_first again = first_of(lines, 0, path[level].at, n); /* the lines run again: from their first, a line sets it before any reads it */
        if (again == READS_IT) return false;
        if (level == depth && again != SETS_IT) return false;          /* the read itself would run again */
        if (reads_line(under, n) != reads_of(lines, n)) return false;  /* the line they are under reads it */
    }
    return true;
}
/* the reads in a line that run once: not in its lines, nor in a later place */
static void reads_once(Node *node, List *found) {
    if (!node) return;
    if (node->what == VARIABLE) { push(found, node); return; }
    unsigned later = node->what == CALL ? later_places(node->word) : 0;
    for (int i = 0; i < node->length; i++) {
        bool once = !has_bit(later, i) && i != node->naming - 1 && node->at[i]->what != BLOCK;
        if (once) reads_once(node->at[i], found);
    }
}

static void mark_lines(const Body *body, List *lines, const Statement *under, Level *path, int depth);
static void mark_under(const Body *body, Node *node, const Statement *line, Level *path, int depth) {
    if (!node) return;
    for (int i = 0; i < node->length; i++) mark_under(body, node->at[i], line, path, depth);
    if (node->block.length) mark_lines(body, &node->block, line, path, depth + 1);
}
static void mark_lines(const Body *body, List *lines, const Statement *under, Level *path, int depth) {
    if (depth >= DEEPEST - 1) return; /* deeper lines are not moved from */
    for (size_t i = 0; i < lines->length; i++) {
        Statement *line = lines->at[i];
        path[depth] = (Level){lines, i, under};
        List reads = {0};
        reads_once(line->node, &reads);
        each(Node, read, &reads) {
            int n = read->variable;
            if (reads_line(line, n) == 1 && !never_moved(body, n) && is_last(path, depth, n)) read->last = true;
        }
        mark_under(body, line->node, line, path, depth);
        if (line->block.length) mark_lines(body, &line->block, line, path, depth + 1);
    }
}
void find_last_reads(Body *body) {
    Level path[DEEPEST] = {{0}};
    mark_lines(body, &body->lines, NULL, path, 0);
}

/* ---- */
static bool in_lines(const List *lines, int n) {
    each(const Statement, line, lines) if (in_node(line->node, n) || in_lines(&line->block, n)) return true;
    return false;
}
bool in_node(const Node *node, int n) {
    if (!node) return false;
    if (node->what == VARIABLE && node->variable == n) return true;
    for (int i = 0; i < node->length; i++) if (in_node(node->at[i], n)) return true;
    return in_lines(&node->block, n);
}
