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
            src/canvas.cpp src/image.cpp
OBJS     := $(patsubst src/%.cpp,$(BUILD)/%.o,$(SRCS))

TEST_BIN := $(BUILD)/tests
TEST_SRC := tests/test_game.cpp
SCREEN_BIN := $(BUILD)/screenshot

.PHONY: all run test screenshots clean fonts win-check

all: $(BIN)

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.cpp | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

$(BIN): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $@ $(LDLIBS)

run: $(BIN)
	./$(BIN)

# A tesztek és a screenshot-eszköz nem linkel X11-et (a logika/UI X-től független).
CORE_SRCS := src/app_host.cpp src/ui.cpp src/game.cpp src/canvas.cpp src/image.cpp

$(TEST_BIN): $(TEST_SRC) $(CORE_SRCS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(TEST_SRC) $(CORE_SRCS) -o $@

test: $(TEST_BIN) cbp-check
	./$(TEST_BIN)

# A Code::Blocks projekt minden célja statikusan linkeljen, különben az exe
# önálló indításakor hiányzó MinGW-s DLL-eket jelez (libgcc_s_seh-1.dll).
cbp-check:
	@python3 tools/check_cbp.py videopoker.cbp

$(SCREEN_BIN): tools/screenshot_main.cpp $(CORE_SRCS) | $(BUILD)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) tools/screenshot_main.cpp $(CORE_SRCS) \
		-o $@ -l:libz.so.1

screenshots: $(SCREEN_BIN)
	./$(SCREEN_BIN) cards build/shots

fonts:
	python3 tools/gen_font.py

# A Windows-os (win32_main.cpp) kód szintaktikai ellenőrzése a windows.h stubbal -
# Linuxon, MinGW nélkül is elkapja a tipikus hibákat.
win-check:
	$(CXX) $(CXXFLAGS) -fsyntax-only -Itools/win_stub -D_WIN32 src/win32_main.cpp
	$(CXX) $(CXXFLAGS) -fsyntax-only -Itools/win_stub -D_WIN32 -DUNICODE -D_UNICODE \
		src/win32_main.cpp
	@echo "win32_main.cpp: szintaxis rendben (ANSI es UNICODE felépítésben is)"

clean:
	rm -rf $(BUILD)
