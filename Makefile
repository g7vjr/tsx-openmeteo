# scripts/build-macos.sh copies these sources into
# <x2-examples>/weatherplugins/OpenMeteo and builds there. TheSky's headers
# use ../../licensedinterfaces paths that only resolve from that directory.
# `make test` does not need the X2 SDK.

CXX ?= c++
PLUGIN = libOpenMeteo.dylib
SDK_HEADER = ../../licensedinterfaces/weatherstationdatainterface.h

PLUGIN_SRCS = main.cpp x2weatherstation.cpp openmeteo.cpp openmeteo_fetch_mac.mm
PLUGIN_OBJS = main.o x2weatherstation.o openmeteo.o openmeteo_fetch_mac.o

TEST_BIN = test/openmeteo-test

CXXFLAGS_COMMON = -Wall -Wextra -std=c++14
PLUGIN_CXXFLAGS = $(CXXFLAGS_COMMON) -O2 -fPIC -DSB_MAC_BUILD -fobjc-arc
PLUGIN_LDFLAGS = -dynamiclib -framework Foundation

.PHONY: all test plugin clean

all: test

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): test/test_openmeteo.cpp openmeteo.cpp openmeteo.h testdata/london.json
	$(CXX) $(CXXFLAGS_COMMON) -g -o $(TEST_BIN) test/test_openmeteo.cpp openmeteo.cpp

plugin: $(PLUGIN)

$(PLUGIN): $(SDK_HEADER) $(PLUGIN_SRCS) OpenMeteo.ui
	@uname | grep -q Darwin || { echo "The TheSky plugin builds on macOS. Run scripts/build-macos.sh there."; exit 1; }
	$(CXX) $(PLUGIN_CXXFLAGS) -c main.cpp -o main.o
	$(CXX) $(PLUGIN_CXXFLAGS) -c x2weatherstation.cpp -o x2weatherstation.o
	$(CXX) $(PLUGIN_CXXFLAGS) -c openmeteo.cpp -o openmeteo.o
	$(CXX) $(PLUGIN_CXXFLAGS) -c openmeteo_fetch_mac.mm -o openmeteo_fetch_mac.o
	$(CXX) $(PLUGIN_LDFLAGS) -o $(PLUGIN) $(PLUGIN_OBJS)

$(SDK_HEADER):
	@echo "Missing $(SDK_HEADER)"
	@echo "Download X2 Examples from bisque.com and run: scripts/build-macos.sh /path/to/x2-examples"
	@exit 1

clean:
	rm -f $(PLUGIN) $(PLUGIN_OBJS) $(TEST_BIN)
