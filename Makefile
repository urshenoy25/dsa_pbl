# Retrosynthesis Pathway Optimizer — Makefile
#
# Targets:
#   make          → Build main binary (./retrosyn)
#   make test     → Build and run test suite (./retrosyn_test)
#   make demo     → Run the full demo (all 5 scenarios + benchmark)
#   make viz      → Run Python visualization script
#   make dot      → Render all .dot files to PNG via Graphviz
#   make clean    → Remove all build artifacts
#   make asan     → Build with AddressSanitizer (memory leak detection)
#   make valgrind → Run valgrind memory check on the demo
#
# Requirements:
#   gcc, make, (optional) graphviz, (optional) python3 + matplotlib

CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude -lm
ASAN    = -fsanitize=address,undefined -g

SRCS    = src/hash_map.c src/min_heap.c src/hypergraph.c \
          src/dijkstra_flat.c src/bpath_solver.c src/pareto_solver.c \
          src/csv_loader.c

MAIN    = src/main.c
TEST    = tests/run_tests.c

TARGET      = retrosyn
TEST_TARGET = retrosyn_test

.PHONY: all test demo viz dot clean asan valgrind help

all: $(TARGET)

$(TARGET): $(SRCS) $(MAIN)
	@echo "[CC] Building $(TARGET)..."
	$(CC) $(CFLAGS) -o $@ $^
	@echo "[OK] Built ./$(TARGET)"

test: $(SRCS) $(TEST)
	@echo "[CC] Building test suite..."
	$(CC) $(CFLAGS) -o $(TEST_TARGET) $(SRCS) $(TEST)
	@echo "[RUN] Running test suite..."
	./$(TEST_TARGET)

demo: $(TARGET)
	@mkdir -p output
	./$(TARGET) --demo

viz:
	python3 viz/plot_results.py

dot:
	@echo "[DOT] Rendering .dot files in output/ to PNG..."
	@for f in output/*.dot; do \
		dot -Tpng "$$f" -o "$${f%.dot}.png" && echo "  [OK] $${f%.dot}.png"; \
	done

asan: $(SRCS) $(MAIN)
	@echo "[CC] Building with AddressSanitizer..."
	$(CC) $(CFLAGS) $(ASAN) -o $(TARGET)_asan $^
	@echo "[OK] Built ./$(TARGET)_asan — run with: ./$(TARGET)_asan --demo"

valgrind: $(TARGET)
	valgrind --leak-check=full --show-leak-kinds=all \
	         --track-origins=yes --error-exitcode=1 \
	         ./$(TARGET) --demo

clean:
	@rm -f $(TARGET) $(TARGET)_asan $(TEST_TARGET)
	@rm -f output/*.dot output/*.png output/*.csv
	@echo "[CLEAN] Build artifacts removed."

help:
	@echo "Targets: all | test | demo | viz | dot | asan | valgrind | clean"
