# Video Póker (Jacks or Better) - build
#
#   make            -> build/videopoker
#   make run        -> fordítás + futtatás
#   make test       -> tesztek (X szerver nélkül)
#   make screenshots-> felület-renderelés PNG-be (build/shots)
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += -Isrc
# A játék csak az X11 futásidejű könyvtárát igényli (fejlesztői csomag nem kell).
# Ha nincs libX11.so link (libx11-dev nélkül), a verziózott .so.6-ot linkeljük.
X11_LINK := $(shell echo 'int main(){return 0;}' | $(CXX) -x c++ - -lX11 -o /dev/null 2>/dev/null && echo '-lX11' || echo '-l:libX11.so.6')
LDLIBS   += $(X11_LINK)

BUILD    := build
BIN      := $(BUILD)/videopoker

SRCS     := src/main.cpp src/app_host.cpp src/ui.cpp src/game.cpp \
            src/canvas.cpp src/image.cpp src/cards_loader.cpp \
            src/secure_store.cpp
OBJS     := $(patsubst src/%.cpp,$(BUILD)/%.o,$(SRCS))

TEST_BIN := $(BUILD)/tests
TEST_SRC := tests/test_game.cpp
SCREEN_BIN := $(BUILD)/screenshot

# A kártyaképeket tartalmazó modul (Linuxon .so, Windowson .dll).
CARD_MODULE := $(BUILD)/libvideopoker_cards.so
PACK_CARDS  := tools/pack_cards.py
CARD_SRCS   := src/cards_dll.cpp
CARD_IMAGES := $(wildcard cards/*.png)

.PHONY: all run test screenshots clean fonts win-check cbp-check cards-module \
        cards-check dll-check cards-resource

# A játék alapból egyetlen bináris (a képek bele vannak linkelve). A külön
# .so (cards-module) csak fejlesztői tartalék, nem kell a fordításhoz.
all: $(BIN)

$(BUILD):
	@mkdir -p $(BUILD)

# A fejléc-függőségeket a fordító generálja (.d fájlok), így egy header
# módosítása után nem maradhat régi objektum (pl. eltérő függvényszignatúra).
$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@

-include $(OBJS:.o=.d)

# A kártyaképeket a játék exe-jébe ágyazzuk (a játék egyetlen fájl legyen).
# A .so csak fejlesztői tartalék; a játék első helyen az exe-ből tölt.
$(BIN): $(OBJS) $(BUILD)/cards_pack.o
	$(CXX) $(CXXFLAGS) $(OBJS) $(BUILD)/cards_pack.o -o $@ $(LDLIBS)

$(BUILD)/cards_pack.o: $(CARD_IMAGES) $(PACK_CARDS) | $(BUILD)
	python3 $(PACK_CARDS) --rc
	python3 tools/embed_cards.py $(BIN)_embed $(BUILD)/cards_pack.o

run: $(BIN)
	./$(BIN)

# A tesztek és a screenshot-eszköz nem linkel X11-et (a logika/UI X-től független).
CORE_SRCS := src/app_host.cpp src/ui.cpp src/game.cpp src/canvas.cpp src/image.cpp \
             src/cards_loader.cpp src/secure_store.cpp

# A kártyaképek modulja: a kártyaképek a "DLL" fájl végére csomagolva.
# A modul a kepeket beolvasas utan azonnal elengedi, de Linuxon a futo
# folyamat altal betoltott .so-t is zarolhatja a rendszer: ilyenkor ideiglenes
# fajlba linkelunk es atomikusan lecsereljuk (futo jatek mellett is mukodik).
$(CARD_MODULE): $(CARD_SRCS) src/cards_dll.h $(CARD_IMAGES) | $(BUILD)
	$(CXX) $(CXXFLAGS) -shared -fPIC $(CPPFLAGS) $(CARD_SRCS) -o $@.tmp
	python3 $(PACK_CARDS) $@.tmp
	@mv -f $@.tmp $@ 2>/dev/null || { echo "HIBA: a $@ nem cserelheto le (fut a jatek?)"; exit 1; }

# A Windows-os eroforras-forras (.rc + .blob): a DNS-ek a cards/*.png-bol.
cards-resource: $(CARD_IMAGES)
	python3 $(PACK_CARDS) --rc

cards-module: $(CARD_MODULE)

# A DLL Windows-buildjének gyakori hibái (dllimport-figyelmeztetés, fájlzár).
dll-check:
	@python3 tools/check_dll_build.py

# A DLL-be csomagolt képek egyezzenek a cards/ mappával.
cards-check: $(CARD_MODULE)
	@python3 $(PACK_CARDS) --check $(CARD_MODULE)

$(TEST_BIN): $(TEST_SRC) $(CORE_SRCS) $(BUILD)/cards_pack.o | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(TEST_SRC) $(CORE_SRCS) \
		$(BUILD)/cards_pack.o -o $@

test: $(TEST_BIN) cbp-check dll-check
	./$(TEST_BIN)

# A Code::Blocks projekt minden célja statikusan linkeljen, különben az exe
# önálló indításakor hiányzó MinGW-s DLL-eket jelez (libgcc_s_seh-1.dll).
cbp-check:
	@python3 tools/check_cbp.py videopoker.cbp

$(SCREEN_BIN): tools/screenshot_main.cpp $(CORE_SRCS) $(BUILD)/cards_pack.o | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) tools/screenshot_main.cpp $(CORE_SRCS) \
		$(BUILD)/cards_pack.o -o $@ -l:libz.so.1 -ldl

screenshots: $(SCREEN_BIN)
	./$(SCREEN_BIN) cards build/shots

fonts:
	python3 tools/gen_font.py

# A Windows-os (win32_main.cpp) kód szintaktikai ellenőrzése a windows.h stubbal -
# Linuxon, MinGW nélkül is elkapja a tipikus hibákat.
WIN_CHECK_SRCS := src/win32_main.cpp src/cards_dll.cpp src/cards_loader.cpp \
                  src/secure_store.cpp
win-check:
	@for f in $(WIN_CHECK_SRCS); do \
	  $(CXX) $(CXXFLAGS) $(CPPFLAGS) -fsyntax-only -Itools/win_stub -D_WIN32 \
	    -DVP_NO_DECLSPEC $$f || exit 1; \
	done
	@for f in $(WIN_CHECK_SRCS); do \
	  $(CXX) $(CXXFLAGS) $(CPPFLAGS) -fsyntax-only -Itools/win_stub -D_WIN32 \
	    -DVP_NO_DECLSPEC -DUNICODE -D_UNICODE $$f || exit 1; \
	done
	@echo "Windows-forrasok: szintaxis rendben (ANSI es UNICODE felépítésben is)"

clean:
	rm -rf $(BUILD)
