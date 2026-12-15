CC ?= gcc
CFLAGS ?= -std=gnu17 -O2 -Wall -Wextra -Werror
SOURCES = src/main.c src/memory.c src/source.c src/words.c src/views.c src/get.c src/hooks.c src/comptime.c src/kinds.c src/emit.c

# what `def-phrase --version` says: the tag it was built from, or the commit; `-dirty` with changes not committed
VERSION := $(shell git -C $(CURDIR) describe --tags --always --dirty 2>/dev/null || echo unknown)

def-phrase: $(SOURCES) src/def-phrase.h .version
	$(CC) $(CFLAGS) -rdynamic -DDEF_PHRASE_VERSION='"$(VERSION)"' $(SOURCES) -ldl -o $@

# changes when the version does, so a pull or a new tag builds again
.version: FORCE
	@[ "$$(cat $@ 2>/dev/null)" = "$(VERSION)" ] || echo "$(VERSION)" > $@
FORCE:

# `def-phrase` as a command: a link to this folder's, so that it finds runtime/
BIN ?= $(HOME)/.local/bin
install: def-phrase
	mkdir -p $(BIN)
	ln -sfn $(CURDIR)/def-phrase $(BIN)/def-phrase

uninstall:
	rm -f $(BIN)/def-phrase

check: def-phrase
	sh tests/run.sh
	sh tests/libs.sh
	python3 tests/examples.py

.PHONY: install uninstall check clean FORCE

clean:
	rm -f def-phrase .version
