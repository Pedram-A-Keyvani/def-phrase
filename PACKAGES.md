# Apps, chapters and packages

## The shape of an app

An app is told like a book: a story, and its chapters.

```
black-jack/
    package.txt               what the app takes from outside
    black-jack.def            the story: what happens, from first to last
    cards/
        cards.def             a chapter: the words about cards
    game/
        game.def              a chapter: the words of the game
```

- **A chapter is a folder with all it needs.** Its files name what they use under `resources`, so it can be read, checked and
  used alone.
- **`cards` under `resources` brings in the whole chapter**, in the story or in another chapter: every file in it, and in its
  parts.
- **A big chapter can have parts**, each a folder with a file of its name: `cards/deck/deck.def`. They name each other as chapters
  do, as `deck`, and `cards/deck` is one alone.
- **One `package.txt` is for the whole app.** The app's own chapters are not listed in it.
- `def-phrase check` says when a file lies beside the story and not in a chapter.

## package.txt

It lists what the app takes from git repositories:

```
start my-app.def

lib from github.com/Pedram-A-Keyvani/def-phrase-lib
    grammar  v0.1.0
    console  v0.1.0
```

| Line | Says |
|---|---|
| `start FILE` | the file the app begins in; a package without it is a library |
| `NAME from ADDRESS` | a book, and what this app calls it |
| `CHAPTER VERSION`, indented under it | a chapter the app takes: the resource `lib/console` |
| `NAME from ADDRESS VERSION` | a package without chapters: `NAME` is all its files, `NAME/FILE` one of them |
| `NAME from ../FOLDER` | another app of the same repository, to use its chapters |
| `needs def-phrase VERSION` | the oldest def-phrase this is for; an older one says that it is too old |
| `packages in .packages` | keep the app's packages in this folder of its own, and not in the one all apps share |
| `replace ADDRESS => FOLDER` | use a folder in place of the repository, while you work on a book |

## Adding a package

```console
def-phrase add my-app lib/random
def-phrase add my-app github.com/someone/black-jack/cards
```

The first adds a chapter of a book the app has, the second one of anyone's app. Run it again to move that chapter, and no other,
to its newest version.

- **What a chapter uses comes with it**, and is not listed.
- **The higher version wins** when two chapters ask for the same one. If your line has to move, `add` says so.
- **Keep `package.sum` with the app.** It records everything the app is built with, and a hash of it.
- **`run` and `build` never download.** `install` and `add` do, into `~/.def-phrase/pkg`, or a [folder of the app](#in-the-apps-own-folder).
- **Add only what you trust.** A package can run C on your computer while your app compiles.

### In the app's own folder

All apps share `~/.def-phrase/pkg`, where each version is kept once. For an app that has everything with it, say so in its `package.txt`:

```
start my-app.def
needs def-phrase v0.62.0
packages in .packages
```

- **`install`, `add`, `run` and `build` use that folder**, whatever `DEF_PHRASE_PKG` says. Without the line, that variable names the
  shared folder.
- **The name starts with a dot**, so that no package is taken for a chapter of the app.
- **`packages in ../.packages`** is one folder for the apps of a repository.
- **Only the app's own line counts**, not that of a package it uses.
- **Leave the folder out of git**: add `.packages/` to `.gitignore`. `package.sum` is enough to install it again.

## Sharing a chapter

Any chapter in a git repository can be used from outside. [Making a library](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/MAKING.md)
says how to write a good one. Give it a version, with a tag that has its name:

```console
git tag cards/v0.1.0
git push origin cards/v0.1.0
```

Chapters it uses need a version too; `def-phrase add` says when one has none. To let `find` rank its phrases well, write
its find index with `def-phrase index --write PROGRAM` ([the format](https://github.com/Pedram-A-Keyvani/def-phrase-lib/blob/main/grammar/def/INDEX.md)).

A library that new apps start with has a chapter `starter`, with the first program in `story.txt`: `def-phrase new my-app from ADDRESS`
takes the program, the chapters it uses, and the name it calls the library by, as `lib` in `lib/console`.
