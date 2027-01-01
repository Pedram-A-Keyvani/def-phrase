/* What a goal and the facts speak of, and what is known of it: made to answer one question, and then left. */
#ifndef WORLD_H
#define WORLD_H
#include "choices.h"

typedef struct { int *at, length, room; } Numbers;
void add_number(Numbers *numbers, int n);

/* A word that is spoken of, with all there is of it here, so that nothing is ever looked for among the others. */
typedef struct { const Choice *choice; int answer; } Answer_of; /* an answer with that word */
typedef struct Phrase {
    Word *word;
    Numbers things;   /* its calls */
    Numbers known[3]; /* those that were taken up, by what they are */
    List answers[3];  /* of Answer_of, in choices: by what they say it is */
} Phrase;

typedef enum { OPEN, SO, NOT_SO } Is;
static inline Is is_so(bool truth) { return truth ? SO : NOT_SO; }
static inline Is opposite(Is is) { return is == SO ? NOT_SO : SO; }

/* each thing once: a value, or a question about values */
typedef struct {
    const Node *node;
    Phrase *phrase;   /* of a call, or NULL */
    int at[8];        /* of a call, the things in its places */
    size_t mark;
    Is is;
    bool taken_up;    /* what follows from it was seen */
    bool is_value;
    Word *from;       /* it is so by a line of this word, or NULL, */
    int because[MOST_ANSWERS], reasons; /* and by these things */
} Thing;

typedef struct {
    Program *program;
    Word *word;          /* whose lines are being proven: its body may be opened, no other; NULL for the program's */
    Thing *things;       /* by number. It moves when it grows */
    int length, room;
    int *found, places;  /* the things by their mark: 1 + the number, or 0 */
    Phrase **phrases;    /* by their word */
    int phrases_length, phrases_room;
    List spoken;         /* of Phrase, in order */
    Numbers kinds_asked; /* the things that ask what kind a value is */
    Numbers values;      /* what a place of a line may be */
    Numbers fresh;       /* what is known, in the order it was found */
    List choices;        /* of Choice */
    int steps;           /* that are left */
    int broken, broken_too; /* a thing that is both so and not so, and the same again for the other; or -1 */
} World;
extern World *world;

Phrase *spoken_of(Word *word);
int thing(const Node *node);                            /* its number */
int thing_in(const Node *node, const int *places);      /* the same with these in its places */
int thing_there(const Node *node, const int *places);   /* -1 when nobody spoke of it */
void add_value(int n);

typedef struct { Word *from; const int *things; int count; } Because;
#define GIVEN (Because){0}
void say(int n, Is is, Because why);

/* kinds_asked.c */
bool asks_kind(const Thing *thing);
void answer_kind(int n);      /* a new thing that asks it, from how its value is written, and from what is known */
void say_other_kinds(int n);  /* what the answer N says of the other questions about the same value */
#endif
