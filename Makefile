CC ?= cc
CXX ?= c++
CFLAGS ?= -O2
CXXFLAGS ?= -O2
WARN := -Wall -Wextra -Wpedantic
BUILD := .build
L4 := $(BUILD)/04
DAG := $(BUILD)/capstone
OS := $(shell uname -s)

ifeq ($(OS),Darwin)
EXT := dylib
SHARED = -dynamiclib -Wl,-install_name,@rpath/$(@F)
RPATH := -Wl,-rpath,@loader_path
DL :=
else
EXT := so
SHARED = -shared -Wl,-soname,$(@F)
RPATH := -Wl,-rpath,'$$ORIGIN'
DL := -ldl
endif

.PHONY: all lab1 lab2 lab3 lab4 capstone
all: lab1 lab2 lab3 lab4 capstone
lab1: $(BUILD)/01/parent $(BUILD)/01/child
lab2: $(BUILD)/02/mc
lab3: $(BUILD)/03/parent $(BUILD)/03/child
lab4: $(L4)/linked $(L4)/runtime
capstone: $(DAG)/scheduler

$(BUILD)/01/%: 01/%.c 01/common.h
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) $< $(LDFLAGS) -o $@

$(BUILD)/02/mc: 02/main.c
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -pthread $< $(LDFLAGS) -o $@

$(BUILD)/03/%: 03/%.c 03/common.h
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -pthread $< $(LDFLAGS) -o $@

$(L4)/lib%.$(EXT): 04/%.c 04/contracts.h
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -std=c11 -fPIC $(SHARED) $< $(LDFLAGS) -o $@

$(L4)/linked: 04/linked.c 04/cli.c 04/cli.h 04/contracts.h $(L4)/libclassic.$(EXT)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -std=c11 04/linked.c 04/cli.c -L$(L4) -lclassic $(RPATH) $(LDFLAGS) -o $@

$(L4)/runtime: 04/runtime.c 04/cli.c 04/cli.h $(L4)/libclassic.$(EXT) $(L4)/libsieve.$(EXT)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -std=c11 -DLIB_EXT='"$(EXT)"' 04/runtime.c 04/cli.c $(DL) $(LDFLAGS) -o $@

$(DAG)/scheduler: capstone/main.cpp capstone/config.cpp capstone/dag.h
	mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARN) -std=c++17 capstone/main.cpp capstone/config.cpp $(LDFLAGS) -o $@
