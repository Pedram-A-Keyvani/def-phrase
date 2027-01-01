/* What the compiler stands on.
 *
 *     what it asks of the system, with standard C where it can be     here
 *     what it keeps, and how a try is taken back                      memory.c
 *     the files it carries inside it, and the cache folder            home.c, written in by pack.c
 */
#include "../inside.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

/* Windows has some of this under other names. What is asked of it is declared here: its own header has
 * names the compiler has too. */
#ifdef _WIN32
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#define SYSTEM(type) __declspec(dllimport) type __stdcall
SYSTEM(void *) CreateFileA(const char *, unsigned long, unsigned long, void *, unsigned long, unsigned long, void *);
SYSTEM(unsigned long) GetFinalPathNameByHandleA(void *, char *, unsigned long, unsigned long);
SYSTEM(int) CloseHandle(void *);
SYSTEM(int) MoveFileExA(const char *, const char *, unsigned long);
SYSTEM(void) Sleep(unsigned long);
SYSTEM(int) SetConsoleOutputCP(unsigned);
#define mkdir(path, mode) _mkdir(path)
#undef X_OK
#define X_OK R_OK /* it cannot be asked whether a file runs */
#define BETWEEN_FOLDERS ";" /* in PATH */
#else
#define BETWEEN_FOLDERS ":"
#endif

/* What is said is the same bytes on every system: Windows would end each line with \r\n, and show
 * letters that are not English as others. */
void system_ready(void) {
#ifdef _WIN32
    _setmode(1, _O_BINARY), _setmode(2, _O_BINARY);
    SetConsoleOutputCP(65001);
#endif
}

/* ---- paths: in the compiler, folders have / between them */
/* a path as a person or the system wrote it, which on Windows can have \ there; NULL stays NULL */
const char *slashed(const char *path) {
#ifdef _WIN32
    char *made = path ? copy(path, strlen(path)) : NULL;
    for (char *c = made; c && *c; c++) if (*c == '\\') *c = '/';
    return made;
#else
    return path;
#endif
}
/* it says where it is by itself, not from another folder: `/...`, or `C:...` on Windows */
bool from_the_top(const char *path) {
#ifdef _WIN32
    if (*path && path[1] == ':') return true;
#endif
    return *path == '/';
}
/* ---- the one path of a file or folder, however it was reached */
static const char *asked_path(const char *path) { /* NULL when it is not there */
#ifdef _WIN32
    char found[4096];
    void *file = CreateFileA(path, 0, 7, NULL, 3, 0x02000000, NULL); /* only to ask about it; a folder too */
    if (file == (void *)-1) return NULL;
    unsigned long length = GetFinalPathNameByHandleA(file, found, sizeof found, 0);
    CloseHandle(file);
    if (!length || length >= sizeof found) return NULL;
    const char *at = !strncmp(found, "\\\\?\\", 4) ? found + 4 : found;
    return slashed(!strncmp(at, "UNC\\", 4) ? form("//%s", at + 4) : at);
#else
    char *found = realpath(path, NULL);
    const char *made = found ? copy(found, strlen(found)) : NULL;
    free(found);
    return made;
#endif
}
/* The system looks at every folder on the way, and a few hundred paths are asked for thousands of times: what was found once is kept.
 * What is not there is asked again, since it may be made. The table is no part of what a try takes back, so its memory is its own. */
typedef struct { char *path, *whole; } Found;
static Found *paths;
static size_t paths_room, paths_length;
static Found *place_of(const char *path) { /* where it is, or goes: the table is never full */
    size_t at = hash_of(path, HASH) & (paths_room - 1);
    while (paths[at].path && strcmp(paths[at].path, path)) at = (at + 1) & (paths_room - 1);
    return &paths[at];
}
static void make_room(void) {
    Found *before = paths;
    size_t room = paths_room;
    paths_room = room ? room * 2 : 1024;
    paths = calloc(paths_room, sizeof *paths);
    if (!paths) fail(NULL, "out of memory");
    for (size_t i = 0; i < room; i++) if (before[i].path) *place_of(before[i].path) = before[i];
    free(before);
}
const char *real_path(const char *path) {
    if (paths_length * 2 >= paths_room) make_room();
    Found *found = place_of(path);
    if (found->path) return found->whole;
    const char *whole = asked_path(path);
    if (!whole) return NULL;
    *found = (Found){strdup(path), strdup(whole)};
    if (!found->path || !found->whole) fail(NULL, "out of memory");
    paths_length++;
    return found->whole;
}
/* the person's own folder, or NULL; and the one for what is soon removed */
const char *home_folder(void) {
    const char *home = getenv("HOME");
#ifdef _WIN32
    if (!home || !*home) home = getenv("USERPROFILE");
#endif
    return slashed(home);
}
const char *folder_for_a_while(void) {
    const char *set = getenv("TMPDIR"); /* Termux has no /tmp */
#ifdef _WIN32
    if (!set || !*set) set = getenv("TEMP");
#endif
    return set && *set ? slashed(set) : "/tmp";
}

/* the network is in the C library everywhere but on Windows; a program that does not use it is the same */
const char *network_library(void) {
#ifdef _WIN32
    return "-lws2_32";
#else
    return NULL;
#endif
}

/* ---- files */
bool is_there(const char *path) { /* a file or a folder */
    struct stat found;
    return !stat(path, &found);
}
bool is_folder(const char *path) {
    struct stat found;
    return !stat(path, &found) && S_ISDIR(found.st_mode);
}
/* Windows opens or moves no file while another run moves it, or has it open: that is over in a moment,
 * so it is tried again, for two seconds at most. */
#ifdef _WIN32
#define TRIES 200
static FILE *opened(const char *path) {
    for (int i = 0;; i++) {
        FILE *file = fopen(path, "rb");
        if (file || errno != EACCES || is_folder(path) || i == TRIES) return file;
        Sleep(10);
    }
}
static bool put_at(const char *from, const char *to, bool in_its_place) {
    for (int i = 0; i < TRIES && (in_its_place || !is_there(to)); i++) {
        if (MoveFileExA(from, to, in_its_place)) return true;
        Sleep(10);
    }
    return false;
}
#else
static FILE *opened(const char *path) { return fopen(path, "rb"); }
#endif
/* all that a file holds, its length in *LENGTH, and a 0 after it; NULL when it cannot be read, and errno says why */
char *bytes_of(const char *path, size_t *length) {
    FILE *file = opened(path);
    if (!file) return NULL;
    size_t room = 4096, got;
    char *all = take(room + 1);
    *length = 0;
    while ((got = fread(all + *length, 1, room - *length, file)) > 0)
        if ((*length += got) == room) {
            char *more = take((room *= 2) + 1);
            all = memcpy(more, all, *length);
        }
    int why = ferror(file) ? errno : 0;
    fclose(file);
    all[*length] = 0;
    return why ? errno = why, NULL : all;
}
static int by_name(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }
/* the names in a folder, in order; none when it is not one */
List names_in(const char *folder) {
    List names = {0};
    DIR *dir = opendir(folder);
    if (!dir) return names;
    for (struct dirent *entry; (entry = readdir(dir));)
        if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..")) push(&names, copy(entry->d_name, strlen(entry->d_name)));
    closedir(dir);
    if (names.length) qsort(names.at, names.length, sizeof *names.at, by_name);
    return names;
}
/* FROM becomes TO, in the place of what TO was */
bool moved(const char *from, const char *to) {
#ifdef _WIN32
    return put_at(from, to, true);
#else
    return !rename(from, to);
#endif
}
/* The same, for a PATH made of what it holds: one that another run put there meanwhile is as good, and
 * stays, as that run may be opening it. */
bool kept_as(const char *mine, const char *path) {
#ifdef _WIN32
    if (put_at(mine, path, false)) return true;
#else
    if (!is_there(path) && !rename(mine, path)) return true;
#endif
    remove(mine);
    return is_there(path);
}
/* how many seconds ago a file changed; 0 when it is not there */
long long age_of(const char *path) {
    struct stat found;
    return stat(path, &found) ? 0 : (long long)time(NULL) - (long long)found.st_mtime;
}
bool used_now(const char *path) { return !utime(path, NULL); } /* false when it is not there */
/* a name no other run of the compiler uses, for what becomes PATH when it is whole */
const char *own(const char *path) { return form("%s.%d", path, (int)getpid()); }
static const char *written(const char *path, const void *from, size_t length) {
    const char *mine = own(path);
    FILE *file = fopen(mine, "wb");
    bool wrote = file && fwrite(from, 1, length, file) == length;
    if ((file && fclose(file)) || !wrote) remove(mine), fail(NULL, "cannot write %s", path);
    return mine;
}
void write_whole(const char *path, const void *from, size_t length) { /* no one sees a part of it */
    const char *mine = written(path, from, length);
    if (!moved(mine, path)) remove(mine), fail(NULL, "cannot write %s", path);
}
void write_once(const char *path, const void *from, size_t length) { /* the same, for a PATH made of what it holds */
    if (!kept_as(written(path, from, length), path)) fail(NULL, "cannot write %s", path);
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
#ifdef _WIN32
    _chmod(path, _S_IREAD | _S_IWRITE); /* git keeps files that cannot be written, and those cannot be removed there */
#endif
    if (!remove(path) || !rmdir(path)) return;
    List inside = names_in(path);
    for (size_t i = 0; i < inside.length; i++) remove_folder(form("%s/%s", path, (char *)inside.at[i]));
    rmdir(path);
}

/* ---- programs */
/* the file of a program called NAME: on Windows, only one that ends in .exe can be started */
const char *program_file(const char *name) {
#ifdef _WIN32
    return form("%s.exe", name);
#else
    return name;
#endif
}
/* where the program that NAME starts is: NAME itself when it has a folder, else in one of those of PATH; or NULL */
const char *found_program(const char *name) {
    if (strchr(slashed(name), '/')) return is_there(name) ? name : NULL;
    const char *path = getenv("PATH");
    char *folders = copy(path ? path : "", strlen(path ? path : ""));
    for (char *folder = strtok(folders, BETWEEN_FOLDERS); folder; folder = strtok(NULL, BETWEEN_FOLDERS)) {
        const char *file = form("%s/%s", folder, program_file(name));
        if (is_there(file) && !is_folder(file) && !access(file, X_OK)) return file;
    }
    return NULL;
}
#ifdef _WIN32
/* A program is given one text there, and takes it apart itself: an argument is in quotes, and \ is
 * written twice before a quote, where it would be read as what keeps the quote. */
static const char *quoted(const char *argument) {
    Text out = {0};
    add(&out, "\"");
    for (const char *c = argument;; c++) {
        size_t slashes = strspn(c, "\\");
        c += slashes;
        for (size_t i = !*c || *c == '"' ? 2 * slashes : slashes; i > 0; i--) add(&out, "\\");
        if (!*c) break;
        add(&out, *c == '"' ? "\\%c" : "%c", *c);
    }
    add(&out, "\"");
    return out.at;
}
/* what goes to NUMBER, what is said (1) or said of errors (2), goes to the file PATH; gives where it went */
static int sent_to(int number, const char *path) {
    int before = _dup(number), file = _open(path, _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (file >= 0) _dup2(file, number), _close(file);
    return before;
}
/* runs a program and waits for it, without the system's command line, which reads quotes its own way */
int start(const List *arguments, const char *said, const char *errors) {
    List all = {0};
    for (size_t i = 0; i < arguments->length; i++) push(&all, (void *)quoted(arguments->at[i]));
    push(&all, NULL);
    fflush(NULL);
    int out = said ? sent_to(1, said) : -1, error = errors ? sent_to(2, errors) : -1;
    const char *file = found_program(arguments->at[0]); /* it would look in the folder it is in before PATH */
    int status = (int)_spawnvp(_P_WAIT, file ? file : arguments->at[0], (const char *const *)all.at);
    if (said) _dup2(out, 1), _close(out);
    if (errors) _dup2(error, 2), _close(error);
    return status;
}
void environment(const char *name, const char *value) { _putenv_s(name, value ? value : ""); }
#else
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
/* what the programs started from now on have for NAME in their environment; nothing when VALUE is NULL */
void environment(const char *name, const char *value) {
    if (value) setenv(name, value, 1);
    else unsetenv(name);
}
#endif
/* what a program says, and what it exits with in *STATUS; what it says of errors is said here, or, when QUIET, not at all */
const char *said_by(const List *arguments, bool quiet, int *status) {
    const char *said = own(form("%s/said", cache_folder())), *errors = quiet ? form("%s.errors", said) : NULL;
    *status = start(arguments, said, errors);
    const char *text = contents(said);
    remove(said);
    if (errors) remove(errors);
    return text;
}
/* where programs are looked for first, by this one and all it starts */
void first_in_path(const char *folder) {
    const char *path = getenv("PATH");
    environment("PATH", form("%s%s%s", folder, BETWEEN_FOLDERS, path ? path : ""));
}
/* The program does the rest in the place of this one, so that stopping this one stops it. Where that
 * cannot be, it is started and waited for. */
_Noreturn void become(const List *arguments) {
#ifndef _WIN32 /* it has one, but whoever started this one would not wait for the other */
    List all = {0};
    for (size_t i = 0; i < arguments->length; i++) push(&all, arguments->at[i]);
    push(&all, NULL);
    fflush(NULL);
    execv(all.at[0], (char **)all.at);
#endif
    exit(start(arguments, NULL, NULL));
}
