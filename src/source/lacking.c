/* The resources that a file lacks. One build tells them all, not one a build: the file is read again with those that are known at its
 * end, by this compiler in another process, until no line asks for another. */
#include <stdio.h>
#include <stdlib.h>
#include "lacking.h"

/* ---- those a message names */
#define RESOURCE "the resource `"
static bool is_about_resource(const char *message) {
    const char *rest;
    return starts(message, "cannot read this sentence without", &rest) || strstr(message, ", which this file does not use: it needs the resource `") ||
           strstr(message, "and no word this file uses has it"); /* a word of a library */
}
static bool has_text(const List *texts, const char *text) {
    each(const char, one, texts) if (same(one, text)) return true;
    return false;
}
static void add_named(List *names, const char *message) {
    for (const char *s = strstr(message, RESOURCE), *end; s; s = strstr(end, RESOURCE)) {
        s += strlen(RESOURCE), end = strchr(s, '`');
        if (!end) return;
        char *name = copy(s, end - s);
        if (!has_text(names, name)) push(names, name);
    }
}
List resources_named(const char *message) {
    List names = {0};
    if (is_about_resource(message)) add_named(&names, message);
    return names;
}

/* ---- what else a file needs */
#define ONLY_ITS_OWN "DEF_PHRASE_ONE_USE" /* set for the reading in the other process: it says only its own */
enum { MOST_ROUNDS = 16 };
static const char *trial_beside(const char *file) { /* a hidden file, so that its resources are found as the file's are */
    const char *name = last_name(file);
    return form("%s.def", own(form("%.*s.%s-uses", (int)(name - file), file, name)));
}
static bool write_trial(const char *trial, const char *text, const List *names) {
    FILE *out = fopen(trial, "wb");
    if (!out) return false;
    fprintf(out, "%s\n\nresources\n", text);
    each(const char, name, names) fprintf(out, "    %s\n", name);
    fclose(out);
    return true;
}
static const char *problems_of(const char *file) { /* as `def-phrase problems` says them */
    List ask = {0};
    push(&ask, (void *)this_compiler()), push(&ask, "problems"), push(&ask, (void *)file);
    int status;
    environment(ONLY_ITS_OWN, "1");
    const char *said = said_by(&ask, true, &status);
    environment(ONLY_ITS_OWN, NULL);
    return said;
}
/* whether the trial asked for more, in another line than NUMBER: one that still fails is wrong for more than a resource */
static bool asks_for_more(const char *trial, int number, List *names) {
    size_t before = names->length;
    const char *line = strchr(problems_of(trial), '\t'), *message = line ? strchr(line + 1, '\t') : NULL;
    if (!message || atoi(line + 1) == number) return false;
    if (is_about_resource(message + 1)) add_named(names, message + 1);
    return names->length > before;
}
static const char *listed_from(const List *names, size_t first) {
    Text all = {0};
    for (size_t n = first; n < names->length; n++)
        add(&all, "%s" RESOURCE "%s`", n == first ? "" : n + 1 == names->length ? " and " : ", ", (char *)names->at[n]);
    return all.at ? all.at : "";
}
/* besides those SAID names, for its line NUMBER; "" when there are none. It runs only when a build has failed already */
const char *more_uses(const char *file, int number, const char *said) {
    if (trying() || getenv(ONLY_ITS_OWN)) return ""; /* no one reads it */
    const char *text = contents(file);
    List names = {0};
    add_named(&names, said);
    size_t first = names.length;
    if (!*text || !first) return "";
    const char *trial = trial_beside(file);
    for (int round = 0; round < MOST_ROUNDS; round++) {
        if (!write_trial(trial, text, &names)) return "";
        if (!asks_for_more(trial, number, &names)) break;
    }
    remove(trial);
    return listed_from(&names, first);
}
