CC ?= gcc
CFLAGS ?= -std=gnu17 -O2 -Wall -Wextra -Werror
SOURCES = src/main.c src/memory.c src/source.c src/words.c src/find.c src/views.c src/show.c src/check.c src/get.c src/hooks.c src/comptime.c src/read.c src/kinds.c src/emit.c

# what `deflang --version` says: the tag it was built from, or the commit; `-dirty` with changes not committed
VERSION := $(shell git -C $(CURDIR) describe --tags --always --dirty 2>/dev/null || echo unknown)

deflang: $(SOURCES) src/deflang.h .version
	$(CC) $(CFLAGS) -rdynamic -DDEFLANG_VERSION='"$(VERSION)"' $(SOURCES) -ldl -o $@

# changes when the version does, so a pull or a new tag builds again
.version: FORCE
	@[ "$$(cat $@ 2>/dev/null)" = "$(VERSION)" ] || echo "$(VERSION)" > $@
FORCE:

# `deflang` as a command: a link to this folder's, so that it finds runtime/
BIN ?= $(HOME)/.local/bin
install: deflang
	mkdir -p $(BIN)
	ln -sfn $(CURDIR)/deflang $(BIN)/deflang

uninstall:
	rm -f $(BIN)/deflang

check: deflang
	sh tests/run.sh
	sh tests/libs.sh
	python3 tests/examples.py

.PHONY: install uninstall check clean FORCE

clean:
	rm -f deflang .version
