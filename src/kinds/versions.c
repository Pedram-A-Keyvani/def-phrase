/* What a word in C takes and gives, as its versions say: `takes int and list, gives float`. A value may be of several kinds, which are
 * told apart only as the app runs: a version fits when it can take some of them, and is sure when it takes all. */
#include "versions.h"

/* ---- kinds by their names */
Kinds takes(const char *kind) {
    static const struct { const char *name; Kinds kinds; } known[] = {
        {"value", ANY}, {"int", INT}, {"float", FLOAT}, {"bool", BOOL}, {"text", TEXT},
        {"list", LISTS}, {"table", TABLE}, {"range", RANGE}, {"stream", STREAM},
        {"list of int", LIST | ITEMS(INT)}, {"list of float", LIST | ITEMS(FLOAT)}, {"list of text", LIST | ITEMS(TEXT)}, {"list of bool", LIST | ITEMS(BOOL)},
    };
    for (size_t i = 0; i < sizeof known / sizeof *known; i++) if (same(kind, known[i].name)) return known[i].kinds;
    return NOTHING;
}
Kinds gives(const Version *version) {
    if (version->back) return version->back;
    if (!version->gives) return NOTHING;
    Kinds kinds = 0;
    each(const char, one, &version->among) kinds |= takes(one);
    return kinds;
}
static Kinds accepted_by(const char *given) { return takes(given) | (same(given, "value") ? AS_READ : 0); } /* any value: one as it is gone through too */
static bool is_as_read(const char *given) { return same(given, "range") || same(given, "stream"); }
/* Names are looked up here, once for each word: a line that says it is gone through many times. */
void kinds_known(Word *word) {
    unsigned as_read = 0;
    each(Version, version, &word->versions) {
        version->back = gives(version);
        for (int n = 0; n < word->takes; n++) {
            const char *given = version->given[n];
            if (!given) continue; /* a block */
            version->accepts[n] = accepted_by(given);
            if (is_as_read(given)) as_read |= 1u << n;
        }
    }
    unsigned block = block_places(word), later = later_places(word);
    int decides = decides_place(word);
    word->places.block = block, word->places.later = later, word->places.decides = decides, word->places.as_read = as_read;
    word->places.known = true;
}

/* ---- whether a version fits */
/* A place for a list of one kind takes a list whose items can only be of that kind. */
static bool can_take(Kinds given, Kinds accepted) {
    if (BASE(given) & BASE(accepted) & ~LIST) return true;
    if (!(given & accepted & LIST)) return false;
    Kinds wanted = ITEMS_OF(accepted), have = ITEMS_OF(given);
    return wanted == KINDS || !have || have & wanted;
}
static bool takes_all(Kinds given, Kinds accepted) {
    if (BASE(given) & ~BASE(accepted)) return false;
    return !(given & LIST) || !(ITEMS_OF(given) & ~ITEMS_OF(accepted));
}
/* a later place is worked out where the C uses it, whatever it gives; only a step, a place given `nothing`, takes no value */
static bool takes_later(const Word *word, const Version *version, int n, Kinds given) {
    return has_bit(block_places(word), n) || !same(version->given[n], "nothing") || !(given & ~NOTHING);
}

typedef enum { THE_LATER_TOO, NOT_THE_LATER } Asked; /* whether the kinds of later places are known, and asked about */
typedef struct { bool can, sure; } Fit;
static Fit fit_of(const Word *word, const Version *version, const Kinds *given, Asked asked) {
    Fit fit = {true, true};
    unsigned later = later_places(word);
    int decides = decides_place(word);
    for (int n = 0; n < word->takes; n++) {
        if (n == word->sets_name - 1) continue; /* the name it sets */
        if (has_bit(later, n)) {
            bool fits = asked == NOT_THE_LATER || takes_later(word, version, n, given[n]);
            fit.can &= fits, fit.sure &= fits;
            continue;
        }
        Kinds accepted = n == decides ? ~(Kinds)0 : version->accepts[n]; /* a question takes any value's truth */
        fit.can &= can_take(given[n], accepted);
        fit.sure &= takes_all(given[n], accepted);
    }
    return fit;
}
int version_for(const Word *word, const Kinds *given, bool *certain) {
    for (size_t k = 0; k < word->versions.length; k++) {
        const Fit fit = fit_of(word, word->versions.at[k], given, NOT_THE_LATER);
        if (!fit.can) continue;
        if (certain) *certain = fit.sure;
        return k;
    }
    return -1;
}
int sure_version(const Word *word, const Kinds *given) {
    for (size_t k = 0; k < word->versions.length; k++)
        if (fit_of(word, word->versions.at[k], given, THE_LATER_TOO).sure) return k;
    return -1;
}

/* ---- what it gives */
static Kinds given_by(const Word *word, const Version *version, const Kinds *given) {
    Kinds kinds = 0;
    for (int n = 0; n < word->takes; n++) if (has_bit(version->gives_places, n)) kinds |= given[n]; /* the value of a place */
    if (version->adds) return kinds | LIST | ITEMS(BASE(listed(given[version->adds - 1])) & KINDS);
    return version->gives || !version->gives_places ? kinds | gives(version) : kinds;
}
Kinds given_back(const Word *word, const Kinds *given) {
    Kinds kinds = 0;
    each(const Version, version, &word->versions) {
        const Fit fit = fit_of(word, version, given, THE_LATER_TOO);
        if (fit.can) kinds |= given_by(word, version, given);
        if (fit.can && fit.sure) break; /* no later one is reached */
    }
    return kinds;
}

/* ---- the name its C sets */
enum { MOST_WAYS = 16 };
static int ways_of(const Kinds *given, int count) { /* for each place, one of its kinds */
    int ways = 1;
    for (int n = 0; n < count && ways <= MOST_WAYS; n++) ways *= __builtin_popcount(BASE(given[n]));
    return ways;
}
static void way_at(const Kinds *given, int count, int way, Kinds *one) {
    for (int n = 0; n < count; n++) {
        Kinds rest = BASE(given[n]);
        int kinds = __builtin_popcount(rest);
        for (int skip = way % kinds; skip; skip--) rest &= rest - 1;
        way /= kinds;
        one[n] = rest & -rest;
        if (one[n] == LIST) one[n] |= given[n] & ITEMS(KINDS);
    }
}
/* for each kind the others can be, the kind of that place in the version that takes it */
Kinds kinds_set(const Word *word, const Kinds *given) {
    Kinds asked[8], kinds = 0;
    for (int n = 0; n < word->takes; n++) {
        bool any = !n || n == decides_place(word);
        asked[n] = has_bit(later_places(word), n) ? NOTHING : any ? INT : given[n];
    }
    for (int way = 0, ways = ways_of(asked, word->takes); way < ways; way++) {
        Kinds one[8];
        way_at(asked, word->takes, way, one);
        int k = sure_version(word, one);
        if (k >= 0) kinds |= takes(((const Version *)word->versions.at[k])->given[0]);
    }
    return kinds;
}

/* ---- how its C is used */
bool in_place_word(const Word *word) { return word->does == CCODE && (later_places(word) || word->ends || word->sets_name); }
bool takes_as_read(const Word *word, int place) { return has_bit(word->places.as_read, place); }
Kinds listed(Kinds kinds) {
    if (!(kinds & AS_READ)) return kinds;
    return (kinds & ~AS_READ) | LIST | (kinds & RANGE ? ITEMS(INT) : 0) | (kinds & STREAM ? ITEMS(TEXT) : 0);
}
