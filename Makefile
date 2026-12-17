# Retrosynthesis Pathway Optimizer - Makefile (GNU make)
# Works on Linux, macOS and Windows (MinGW / MSYS2). For Visual Studio use CMake.
#
#   make          build ./retrosyn
#   make run      build and open the interactive menu
#   make test     build and run the unit tests
#   make demo     run every scenario, drug query and the benchmark
#   make viz      draw charts / graphs from output/ (needs Python + matplotlib)
#   make clean    remove build files

CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2
LIBS   = -lm

ifeq ($(OS),Windows_NT)
    EXE    = .exe
    RUN    =
    RM     = del /Q /F
    PYTHON = python
else
    EXE    =
    RUN    = ./
    RM     = rm -f
    PYTHON = python3
endif

DS_SRC   = src/ds/vector.c src/ds/list.c src/ds/stack.c src/ds/queue.c src/ds/heap.c \
           src/ds/hashmap.c src/ds/bst.c src/ds/trie.c src/ds/dsu.c
CORE_SRC = $(DS_SRC) src/util.c src/ui.c src/strbuf.c src/graph.c src/loader.c \
           src/plan.c src/dijkstra.c src/bpath.c src/pareto.c src/scenarios.c \
           src/benchmark.c src/smiles.c src/rxntext.c
HEADERS  = $(wildcard src/*.h src/ds/*.h)

APP  = retrosyn$(EXE)
TEST = retrosyn_tests$(EXE)

.PHONY: all run test demo viz clean

all: $(APP)

$(APP): $(CORE_SRC) src/main.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(CORE_SRC) src/main.c $(LIBS)

$(TEST): $(CORE_SRC) tests/test_main.c $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(CORE_SRC) tests/test_main.c $(LIBS)

test: $(TEST)
	$(RUN)$(TEST)

run: $(APP)
	$(RUN)$(APP)

demo: $(APP)
	$(RUN)$(APP) --demo

viz:
	$(PYTHON) viz/plot_results.py

clean:
	-$(RM) $(APP) $(TEST)
