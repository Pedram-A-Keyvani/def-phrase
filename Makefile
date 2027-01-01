# asked of the compiler itself: not every shell on Windows says OS
ifneq ($(findstring w64,$(shell $(if $(filter default,$(origin CC)),gcc,$(CC)) -dumpmachine 2>/dev/null)),)
# its C library writes a number as big as a pointer (`%zu`) as ours does only when asked, and gcc warns of it all the same
CFLAGS ?= -std=gnu17 -D__USE_MINGW_ANSI_STDIO=1 -O2 -Wall -Wextra -Wno-format -Wno-format-extra-args
ifeq ($(origin CC),default)
CC = gcc
endif
endif
CC ?= gcc
CFLAGS ?= -std=gnu17 -O2 -Wall -Wextra -Werror
# `src/main.c` is where the compiler starts; each part of it is a folder
OBJECTS = main $(COMMANDS:%=commands/%) $(SOURCE:%=source/%) $(LOAD:%=load/%) $(HOOKS:%=hooks/%) $(KINDS:%=kinds/%) $(FOLLOWS:%=follows/%) $(PROOFS:%=proofs/%) $(WRITE:%=write/%) $(MAKING:%=making/%) $(PACKAGES:%=packages/%) $(SYSTEM:%=system/%)
LOAD = load texts files resources entries facts slots told phrases places parts word languages self
PACKAGES = packages addresses manifest edits books kept uses choose built
SOURCE = source raw tokens signs fails record pieces lacking
FOLLOWS = follows filled choices world last kinds_asked numbers steady
PROOFS = proofs questions ways running gives needed loops unproven proven
KINDS = kinds versions bodies instances answers lost endless walks report
MAKING = making compiler keeping
COMMANDS = commands asked of_language told_command told_program sentences vocabulary
HOOKS = hooks comptime views
SYSTEM = system memory home
WRITE = write cuts functions lines calls in_place tries machines values names steps shared
SOURCES = $(OBJECTS:%=src/%.c) src/hooks/plain.c

# what `def-phrase --version` says: the tag it was built from, or the commit; `-dirty` with changes not committed
VERSION := $(shell git -C $(CURDIR) describe --tags --always --dirty 2>/dev/null || echo unknown)
# what the compiler carries inside it, so that it works wherever it is put (src/system/home.c): what the C of apps and
# hooks is compiled with, and its own objects, for a compiler with the hooks of libraries (src/hooks/hooks.c)
HEADERS = $(wildcard src/*.h src/*/*.h)
MADE = $(patsubst %,build/%.o,$(notdir $(OBJECTS)))
CARRIED = runtime/dl.c runtime/dl.h src/def-phrase.h src/inside.h KERNEL.md
# a compiler that is used where it is built carries its own objects. One made to be used elsewhere (`make package`) carries
# its sources, and compiles them there once, at its first use: objects are for one system's C library, sources for all
ifdef PACKAGE
OWN = $(SOURCES:src/hooks/plain.c=) $(HEADERS)
else
OWN = $(MADE)
endif
# tells what one compiler keeps from what another does
BUILD = $(shell { cat $(SOURCES) $(HEADERS) $(CARRIED) .version; echo '$(CC) $(CFLAGS) $(PACKAGE) $(BESIDE)'; } | cksum)

def-phrase: $(SOURCES) $(HEADERS) src/system/pack.c $(CARRIED) .version
	mkdir -p build
	cd build && $(CC) $(CFLAGS) -DDEF_PHRASE_VERSION='"$(VERSION)"' -DOBJECTS='"$(OBJECTS)"' -DBUILD='"$(BUILD)"' $(if $(BESIDE),-DBESIDE='"$(BESIDE)"') -c $(SOURCES:%=../%)
	$(CC) $(CFLAGS) src/system/pack.c -o build/pack
	build/pack $(foreach file,$(sort $(CARRIED) $(OWN)),$(file)=$(file)) > build/carried.c
	$(CC) $(LDFLAGS) $(MADE) build/plain.o build/carried.c -o $@

# changes when the version does, so a pull or a new tag builds again
.version: FORCE
	@[ "$$(cat $@ 2>/dev/null)" = "$(VERSION)" ] || echo "$(VERSION)" > $@
FORCE:

# `def-phrase` as a command: a link to this folder's, so that building it again is enough
BIN ?= $(HOME)/.local/bin
# the compiler as a file to download: `make package` makes `def-phrase`, which works on other computers like this one.
# A C compiler may go with it: BESIDE=FOLDER says where its programs are, from the folder of `def-phrase`
package:
	rm -f def-phrase
	$(MAKE) PACKAGE=yes def-phrase

install: def-phrase
	mkdir -p $(BIN)
	ln -sfn $(CURDIR)/def-phrase $(BIN)/def-phrase

uninstall:
	rm -f $(BIN)/def-phrase

check: def-phrase
	sh tests/all.sh

.PHONY: package install uninstall check clean FORCE

clean:
	rm -f def-phrase .version build/*.o build/carried.c build/pack
