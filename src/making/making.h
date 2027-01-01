/* C becomes an app. */
#ifndef MAKING_H
#define MAKING_H
#include "../inside.h"

unsigned long long made_with(const char *flags); /* a number for what a build is made of besides the program's C */
int build_app(const char *c, const char *out);   /* what the compiler exits with */
int run_app(const char *c);                      /* the same; it may not come back: the app goes on in the place of the compiler */
#endif
