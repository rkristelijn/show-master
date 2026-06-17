CXX = clang++
CXXFLAGS = -std=c++20 -O2 -I src -I vendor -I vendor/signalsmith-stretch -I /opt/homebrew/include
LDFLAGS = -framework CoreAudio -framework AudioToolbox -framework CoreFoundation -lpthread -L/opt/homebrew/lib -lkeyfinder

all: show-master show-master-tui

show-master: src/main.cpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

show-master-tui: src/tui_main.cpp
	$(CXX) $(CXXFLAGS) $< -o $@ $(LDFLAGS)

test_bin: tests/test_playlist.cpp
	$(CXX) $(CXXFLAGS) -I src $< -o $@

test_phrase: tests/test_phrase_detection.cpp
	$(CXX) $(CXXFLAGS) -I src $< -o $@

test: test_bin test_phrase
	./test_bin
	./test_phrase

clean:
	rm -f show-master show-master-tui test_bin

.PHONY: all test clean
