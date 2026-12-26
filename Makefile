# Cần: g++ make pkg-config libibus-1.0-dev
PKG_CONFIG ?= pkg-config
CXXFLAGS ?= -O2 -g
override CXXFLAGS += -std=c++17 -Wall -Wextra -Wno-missing-field-initializers $(shell $(PKG_CONFIG) --cflags ibus-1.0)
LDLIBS += $(shell $(PKG_CONFIG) --libs ibus-1.0)

build/ibus-engine-unikeyvn: src/engine.cpp src/vnword.cpp src/vnword.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) src/engine.cpp src/vnword.cpp -o $@ $(LDFLAGS) $(LDLIBS)

test: tests/test_core.cpp src/vnword.cpp src/vnword.h
	@mkdir -p build
	$(CXX) -std=c++17 -O2 -Wall -Wextra tests/test_core.cpp src/vnword.cpp -o build/test_core
	./build/test_core

clean:
	rm -rf build
.PHONY: test clean
