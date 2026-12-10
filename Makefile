# CampusPrint build (GNU make + g++, C++20, no third-party libraries)
#
#   make            build the server, the legacy CLI and the test runner
#   make test       build and run the acceptance / unit tests
#   make run        start the web application on http://localhost:8080
#   make legacy     run the legacy baseline console demo
#   make clean      remove build output

CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic
LDFLAGS  ?=
CPPFLAGS += -Isrc -MMD -MP
LDLIBS   += -pthread

BUILD := build
PORT  ?= 8080

LIB_SRCS  := $(wildcard src/common/*.cpp src/legacy/*.cpp src/refactored/*.cpp src/api/*.cpp)
LIB_OBJS  := $(LIB_SRCS:%.cpp=$(BUILD)/obj/%.o)
TEST_SRCS := $(wildcard tests/*.cpp)
TEST_OBJS := $(TEST_SRCS:%.cpp=$(BUILD)/obj/%.o)

SERVER := $(BUILD)/campusprint
LEGACY := $(BUILD)/campusprint_legacy
TESTS  := $(BUILD)/campusprint_tests

.PHONY: all test run legacy clean

all: $(SERVER) $(LEGACY) $(TESTS)

$(SERVER): $(BUILD)/obj/src/apps/server_main.o $(LIB_OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(LEGACY): $(BUILD)/obj/src/apps/legacy_main.o $(LIB_OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(TESTS): $(TEST_OBJS) $(LIB_OBJS)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

test: $(TESTS)
	./$(TESTS)

run: $(SERVER)
	./$(SERVER) --port $(PORT) --web web

legacy: $(LEGACY)
	./$(LEGACY)

clean:
	rm -rf $(BUILD)

-include $(LIB_OBJS:.o=.d) $(TEST_OBJS:.o=.d) $(BUILD)/obj/src/apps/server_main.d $(BUILD)/obj/src/apps/legacy_main.d
