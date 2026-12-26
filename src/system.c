/* What the compiler asks of the system, in one place, and with standard C where it can be. */
#include "inside.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ---- files */
bool is_there(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file) fclose(file);
    return file;
}
/* a name no other run of the compiler uses, for what becomes PATH when it is whole */
const char *own(const char *path) { return form("%s.%d", path, (int)getpid()); }
void write_whole(const char *path, const void *from, size_t length) { /* no one sees a part of it */
    const char *mine = own(path);
    FILE *file = fopen(mine, "wb");
    bool wrote = file && fwrite(from, 1, length, file) == length;
    if ((file && fclose(file)) || !wrote || rename(mine, path)) remove(mine), fail(NULL, "cannot write %s", path);
}
static bool make_folder(const char *path) { return !mkdir(path, 0777); }
void make_folders(const char *path) { /* those over it too */
    for (const char *c = path + 1; *path && *c; c++)
        if (*c == '/') make_folder(copy(path, c - path));
    make_folder(path);
}
/* a new folder, its name START and a number; NULL when none can be made */
const char *new_folder(const char *start) {
    for (int n = 0; n < 1000; n++) {
        const char *folder = form("%s%d-%d", start, (int)getpid(), n);
        if (!mkdir(folder, 0700)) return folder;
    }
    return NULL;
}
void remove_folder(const char *path) { /* with what is in it; a link is removed, not what it leads to */
    if (!remove(path)) return;
    DIR *dir = opendir(path);
    if (!dir) return;
    List inside = {0};
    for (struct dirent *entry; (entry = readdir(dir));)
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) push(&inside, form("%s/%s", path, entry->d_name));
    closedir(dir);
    for (size_t i = 0; i < inside.length; i++) remove_folder(inside.at[i]);
    remove(path);
}

/* ---- programs */
/* an argument as a command line has it: in quotes, so that a space in it does not end it */
static void add_quoted(Text *out, const char *argument) {
    add(out, "%s\"", out->length ? " " : "");
    for (const char *c = argument; *c; c++) add(out, strchr("\"\\$`", *c) ? "\\%c" : "%c", *c);
    add(out, "\"");
}
/* Runs a program and waits for it; gives what it exits with, 0 when all went well. What it says goes
 * to the file SAID, and what it says of errors to the file ERRORS, when there is one. `system` gives
 * the exit code itself, or that times 256, by the system. */
int start(const List *arguments, const char *said, const char *errors) {
    Text command = {0};
    for (size_t i = 0; i < arguments->length; i++) add_quoted(&command, arguments->at[i]);
    if (said) add(&command, " >"), add_quoted(&command, said);
    if (errors) add(&command, " 2>"), add_quoted(&command, errors);
    fflush(NULL);
    int status = system(command.at);
    return status > 255 ? status / 256 : status;
}
/* what a program says, and what it exits with in *STATUS; what it says of errors is said here, or, when QUIET, not at all */
const char *said_by(const List *arguments, bool quiet, int *status) {
    const char *said = own(form("%s/said", cache_folder())), *errors = quiet ? form("%s.errors", said) : NULL;
    *status = start(arguments, said, errors);
    const char *text = contents(said);
    remove(said);
    if (errors) remove(errors);
    return text;
}
/* what the programs started from now on have for NAME in their environment; nothing when VALUE is NULL */
void environment(const char *name, const char *value) {
    if (value) setenv(name, value, 1);
    else unsetenv(name);
}
/* The program does the rest in the place of this one, so that stopping this one stops it. Where that
 * cannot be, it is started and waited for. */
_Noreturn void become(const List *arguments) {
    List all = {0};
    for (size_t i = 0; i < arguments->length; i++) push(&all, arguments->at[i]);
    push(&all, NULL);
    fflush(NULL);
    execv(all.at[0], (char **)all.at);
    exit(start(arguments, NULL, NULL));
}
