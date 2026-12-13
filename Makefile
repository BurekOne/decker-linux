# Decker for Linux: native build of Decker 1.12 on a small MFC shim over SDL2.
#
#   make                      -> build/release/decker-overcash
#   make SAN=1                -> AddressSanitizer + UBSan build in build/san
#   make run                  -> build and run from the source tree
#   make rc                   -> regenerate src/mfc/rcdata.cpp from Decker.rc
#   make install PREFIX=/usr [DESTDIR=/tmp/stage]
#
# Requires: a C++17 compiler, SDL2, SDL2_ttf, SDL2_mixer, fontconfig.

CXX ?= g++
SAN ?= 0
ifeq ($(SAN),1)
OUT ?= build/san
CXXFLAGS ?= -O1 -g
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
else
OUT ?= build/release
CXXFLAGS ?= -O2 -g
endif

APP_ID ?= decker-overcash
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DATAROOTDIR ?= $(PREFIX)/share
DATADIR ?= $(DATAROOTDIR)/$(APP_ID)

PKGS := sdl2 SDL2_ttf SDL2_mixer fontconfig
CXXFLAGS += -std=gnu++17 -Wall -Werror=conditionally-supported -Werror=format -Wno-error=nonnull -Wno-unused-variable -Wno-unused-but-set-variable \
            -Wno-sign-compare -Wno-parentheses -Wno-misleading-indentation \
            -Wno-unknown-pragmas -Wno-unused-function -Wno-unused-value \
            -Isrc/mfc -Isrc/game $(shell pkg-config --cflags $(PKGS)) $(SANFLAGS) \
            -DSHIM_APP_ID='"$(APP_ID)"' -DSHIM_DATADIR='"$(DATADIR)"'
LDFLAGS += $(SANFLAGS)
LDLIBS += $(shell pkg-config --libs $(PKGS))

MFC_SRC := $(wildcard src/mfc/*.cpp)
GAME_SRC := $(filter-out src/game/StdAfx.cpp,$(wildcard src/game/*.cpp))
OBJ := $(patsubst src/%.cpp,$(OUT)/obj/%.o,$(MFC_SRC) $(GAME_SRC))
DEP := $(OBJ:.o=.d)
BIN := $(OUT)/$(APP_ID)

all: $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(LDFLAGS) $^ -o $@ $(LDLIBS)

$(OUT)/obj/%.o: src/%.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include $(DEP)

src/mfc/rcdata.cpp: src/game/Decker.rc src/game/resource.h tools/rc2cpp.py
	python3 tools/rc2cpp.py src/game/Decker.rc src/mfc/rcdata.cpp

rc: src/mfc/rcdata.cpp

run: $(BIN)
	DECKER_DATADIR=$(CURDIR)/data $(BIN)

install: $(BIN)
	install -Dm755 $(BIN) $(DESTDIR)$(BINDIR)/$(APP_ID)
	install -dm755 $(DESTDIR)$(DATADIR)
	cp -r data/. $(DESTDIR)$(DATADIR)/
	find $(DESTDIR)$(DATADIR) -type f -exec chmod 644 {} +
	find $(DESTDIR)$(DATADIR) -type d -exec chmod 755 {} +
	install -Dm644 packaging/$(APP_ID).desktop $(DESTDIR)$(DATAROOTDIR)/applications/$(APP_ID).desktop
	install -Dm644 packaging/$(APP_ID).png $(DESTDIR)$(DATAROOTDIR)/icons/hicolor/32x32/apps/$(APP_ID).png
	install -Dm644 packaging/$(APP_ID)-128.png $(DESTDIR)$(DATAROOTDIR)/icons/hicolor/128x128/apps/$(APP_ID).png
	install -Dm644 LICENSE $(DESTDIR)$(DATAROOTDIR)/licenses/$(APP_ID)/LICENSE
	install -Dm644 LICENSE.GPL-2 $(DESTDIR)$(DATAROOTDIR)/licenses/$(APP_ID)/LICENSE.GPL-2
	install -Dm644 README.md $(DESTDIR)$(DATAROOTDIR)/doc/$(APP_ID)/README.md

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(APP_ID)
	rm -rf $(DESTDIR)$(DATADIR)
	rm -f $(DESTDIR)$(DATAROOTDIR)/applications/$(APP_ID).desktop
	rm -f $(DESTDIR)$(DATAROOTDIR)/icons/hicolor/32x32/apps/$(APP_ID).png
	rm -f $(DESTDIR)$(DATAROOTDIR)/icons/hicolor/128x128/apps/$(APP_ID).png
	rm -rf $(DESTDIR)$(DATAROOTDIR)/licenses/$(APP_ID) $(DESTDIR)$(DATAROOTDIR)/doc/$(APP_ID)

clean:
	rm -rf build

.PHONY: all rc run install uninstall clean
