CC ?= gcc
CFLAGS ?= -std=gnu17 -O2 -Wall -Wextra -Werror
OBJECTS = main memory source words views get system hooks comptime kinds emit
SOURCES = $(OBJECTS:%=src/%.c) src/plain.c

# what `def-phrase --version` says: the tag it was built from, or the commit; `-dirty` with changes not committed
VERSION := $(shell git -C $(CURDIR) describe --tags --always --dirty 2>/dev/null || echo unknown)
# tells the compilers made of these objects from those made of others
BUILD = $(shell cat $(SOURCES) src/def-phrase.h .version | cksum)

# the objects stay in build/: a compiler with the hooks of libraries is made of them too (src/hooks.c)
def-phrase: $(SOURCES) src/def-phrase.h .version
	mkdir -p build
	cd build && $(CC) $(CFLAGS) -DDEF_PHRASE_VERSION='"$(VERSION)"' -DOBJECTS='"$(OBJECTS)"' -DBUILD='"$(BUILD)"' -c $(SOURCES:%=../%)
	$(CC) $(OBJECTS:%=build/%.o) build/plain.o -o $@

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
	rm -f def-phrase .version build/*.o
