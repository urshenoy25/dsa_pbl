# 12. Design decisions

Every choice worth defending, the alternatives, and why they lost. Where a
decision is a compromise, it is written as one.

---

## Modelling

### Why a hypergraph and not a graph

An edge joins one vertex to one vertex; a reaction needs **all** of its
reactants at once. Flattening the reaction into independent edges makes the
problem fit Dijkstra and makes the answer wrong — measurably so: 90–100% of
flattened Dijkstra's routes in the benchmark are unusable. The whole project
exists to demonstrate this, so the baseline is kept and labelled rather than
deleted.

### Why one product per reaction

Real reactions produce by-products. Allowing several heads would mean
tracking which products are wanted and which are waste, and the search would
need to decide whether a by-product counts as "obtained". A reaction with
two useful products can be written as two reactions. The simplification buys
a much simpler model for very little loss in a teaching project.

### Why search forwards, not backwards

"Retrosynthesis" means working backwards, which is how a chemist thinks. The
program searches forwards from the purchasable set anyway.

Forwards, the AND condition is a counter reaching zero — O(1) per reactant.
Backwards, expanding a reaction creates several sub-goals that must all be
solved and whose solutions may share intermediates, so you are managing a
set of open goals rather than a frontier. Same answers, far less machinery.
The backwards view returns at the end, when the plan is reconstructed from
the target by following `made_by[]`.

### Why integer ids everywhere

Molecules and reactions are referred to by array index. Following a
reference is one memory access, every per-molecule working array is a plain
array indexed the same way, and there are no dangling pointers when the
arrays grow. The cost is that an id is meaningless without its `Graph`,
which is fine since nothing outlives the graph.

---

## Data structures

### Lazy deletion instead of decrease-key

Textbook Dijkstra lowers a vertex's priority inside the heap. That needs a
`pos[]` array mapping vertex to heap index, maintained by every swap, plus a
`decrease_key` operation — roughly double the heap's code.

Instead we push a second copy at the lower cost and skip stale copies on the
way out:

```c
if (done[u]) continue;
```

The heap can hold R items instead of V, so a pop is O(log R) rather than
O(log V); since R < V², the bound O((V + R) log V) is unchanged. The heap
stays at about 60 lines and the `done[]` array it needs existed anyway.

**This is the single best example in the project of the simplicity
principle**: same complexity, half the code, no loss.

### Chaining instead of open addressing in the hash map

Open addressing is more cache-friendly and avoids a pointer per entry. It
also needs tombstones for deletion, and degrades sharply as the table fills.
Chaining degrades gracefully, is much easier to get right, and this map
never deletes anything.

### A linked list for adjacency, not a vector

A vector of vectors would have better cache behaviour. The linked list was
chosen because adjacency lists are built once and then only walked front to
back — what a linked list is actually good at — and because it gives the
pointer work in the coursework a real job. **A vector would be marginally
faster; at this scale the difference does not show.** Stated plainly rather
than defended.

### A BST when sorting would do

Sorting an array would be faster for the alphabetical listing. The BST earns
its place by making sorted order a property of the structure rather than a
separate step, and by being the natural home for in-order traversal and
tree height. It is the most "coursework" of the nine structures, and the
program prints its height (12 against a best case of 6) so the cost of not
rebalancing is visible rather than hidden.

### No self-balancing

An AVL or red-black tree would guarantee O(log n) at the cost of rotation
logic that would roughly triple the file. The tree is rebuilt on demand for
a display feature and every lookup that matters goes through the hash map,
so the simple version wins — but the height is printed because the
limitation is real.

### A 95-pointer array in each trie node

760 bytes per node, almost all NULL. A child map or a ternary search tree
would be far smaller. For a few hundred molecules the waste is a few hundred
kilobytes and the array gives O(1) child lookup with no hashing. This is the
first structure that would need replacing on a real chemical database, and
that is noted in [Data structures](04-data-structures.md).

### Union-Find when BFS would do

Finding connected components with BFS is the same O(V + E). Union-Find is
used because it is incremental — each reaction merges as it is read, no
second pass, no visited array — and because it is the natural place to show
path compression and union by rank.

---

## Algorithms

### Search on tree cost, report plan cost

The search adds reactant costs up, so a shared intermediate is counted once
per use. The real plan pays for it once. Computing true DAG costs *during*
the search would mean tracking, for every partial solution, the set of
intermediates already paid for — turning shortest path into a set-cover-like
problem, which is NP-hard.

So: search on tree cost, report plan cost, and **print both** so the gap is
visible. For a convergent synthesis the plan cost is always ≤ the tree cost,
so the reported number is never an overstatement. This is a real
approximation and is called out, not hidden. See
[Plans and costs](07-plans-and-costs.md).

### Three verdicts instead of valid/invalid

The first version reported a boolean `valid`. That hid the more interesting
failure. Splitting it into `executable` / `incomplete` / `impossible`
revealed that *incomplete* is the **more common** of the two failures
(50–57% against 40–43%) and the more fundamental one: a path cannot express
two branches joining, so any convergent target defeats flattening even when
every chemical involved is obtainable.

The benchmark table changed from one column reading "40% wrong" to two
columns totalling 90–100%. Same code, same behaviour — the measurement had
simply been hiding most of the result.

### Caps on the Pareto front

`MAX_FRONT` (16) per molecule and `MAX_LABELS` (200,000) overall. With a
full front a genuine option can be missed. Exact multi-objective shortest
paths are NP-hard in general, so some bound is unavoidable.

That the cap does not bind here was verified, not assumed: rebuilding with
`MAX_FRONT` at 64 gives identical Pareto output for every target in the
dataset.

### An immutable label pool

Fronts hold indices into a pool that only ever grows. A label pushed out of
a front still exists, because routes already referring to it must remain
reconstructable. An earlier version reused slots and could rebuild the wrong
route. Never deleting removes the whole class of bug, and the memory cost is
bounded by `MAX_LABELS`.

### A queue for Pareto, a heap for the others

With one objective there is always a cheapest unfinished molecule to
finalise, so a heap works and each molecule settles once. With two
objectives there is no single "cheapest", and a molecule can gain a better
option long after it was first reached — so it is a label-correcting search
driven by a worklist queue instead.

---

## Code style

### `xmalloc` exits instead of returning NULL

In a program this size there is no useful recovery from running out of
memory. Making allocation never fail removes a check from every call site
across 25 files, and lets the rest of the code assume success. In a library
this would be wrong; here it is a large, cheap simplification.

### No fixed limits except `MAX_REACTANTS`

The original version had `MAX_VERTICES 8192` and a 12 MB `Hypergraph`
struct that had to be heap-allocated to avoid overflowing the stack.
Everything now grows by doubling. The one remaining cap is 8 reactants per
reaction, a fixed array inside `Reaction` that keeps it a flat value with no
per-reaction allocation. Real reactions have two or three; both readers
report a clear error past eight.

### One concept per file

Each `ds/` file is 25–85 lines and does one thing. That is what makes the
structures legible as structures — and what let the whole presentation layer
be rewritten without touching a single solver.

### Comments explain why, not what

`vec_push` has no comment. The doubling strategy does, because the *reason*
is not visible in the code. Technique names are used so they can be looked
up: "cycle guard", "AND rule", "path compression", "lazy deletion".

---

## Cross-platform

### C11 only, no extensions

Builds with GCC, Clang and MSVC. No POSIX-only calls, no compiler
extensions, no `#pragma`.

### Every OS difference wrapped exactly once

| Difference | Handled in |
|---|---|
| `mkdir` vs `_mkdir` | `util.c` |
| `strcasecmp` is not standard | `util.c` |
| `rand()` differs between platforms | `benchmark.c` |
| `.exe`, `del` vs `rm` | `Makefile` |
| MSVC warnings | `CMakeLists.txt` |
| `isatty`, console colour, `Sleep` vs `nanosleep` | `ui.c` |

Only `util.c` and `ui.c` contain an `#ifdef`.

### Its own random generator

The benchmark cannot use `rand()`: the same seed gives different sequences
on different platforms and C libraries, so the numbers would not be
comparable between machines. Eight lines of xorshift32 fix that.

### Both Make and CMake

Make is what a student runs. CMake covers Visual Studio and gives `ctest`.
Keeping both means one source list in two places — a real if small cost,
accepted because dropping either would exclude a platform.

---

## The interface

### A terminal interface, not a GUI

GTK does not travel to Windows; Qt means C++ and a large dependency; Tkinter
is not installed everywhere and would move the interface into another
language; SDL means drawing every button by hand. A browser-based interface
was built and then removed: it worked, but it put an HTTP server, a JSON
layer and 400 lines of HTML between the user and a program whose actual
subject is nine data structures in C.

What replaced it is `ui.c` — 238 lines, no dependencies, and the whole
project stays in one language.

### Colour and animation that switch themselves off

The rule that makes a decorated interface safe in a program that is also
piped, tested and redirected:

```c
fancy = is_terminal() && getenv("NO_COLOR") == NULL;
```

When false, colour constants become empty strings, box characters fall back
to ASCII, spinners print nothing, delays are skipped and `ui_pause` does not
wait. `./retrosyn --demo > report.txt` is clean plain text, and `make test`
is unaffected.

Getting this wrong is the usual failure of decorated CLIs: escape codes in
log files and progress bars in test output. Deciding it once, in one place,
costs nothing afterwards.

### The menu does not clear the screen

The first version cleared the screen and redrew the banner after every
action — which destroyed the result the user had just asked for. The menu is
now reprinted beneath the output, so a whole session can be scrolled back
through. An obvious point only once you watch someone use it.

### Strict CSV, forgiving text

`loader.c` rejects an unknown molecule: in a curated dataset that is a typo,
and inventing a molecule would hide it. `rxntext.c` creates unknown
molecules silently: you are writing the network as you go, and demanding
declarations first would make it tedious. Different inputs, different
contracts, both deliberate.

### Depth-zero scanning in the parser

`+`, `@`, `-` and `:` are all meaningful in SMILES. Separators only count
outside `( )` and `[ ]`, so `[NH4+] + C[C@H](N)C -> P @ 1.0 1.0` parses
correctly. There is a test for exactly this, because it is the most likely
place for the parser to break.

### Two tests that must both pass to call something SMILES

Chemical names use the same punctuation as SMILES, so structural characters
alone are not enough: `1-(4-Isobutylphenyl)ethanol` has parentheses. The
second test requires every letter outside brackets to spell an organic-subset
atom — the `u` in "Isobutyl" and the `y` in "Hydroxy" are not elements.
Without it the program flagged half the dataset's names as broken SMILES.
That was a real bug, and it is now covered by tests.

---

## What would change at ten times the scale

Honest limitations, in the order they would start to hurt:

1. **Trie memory** — 95 pointers per node. Switch to a child map or a
   ternary search tree.
2. **BST balance** — height 12 at 49 molecules. Needs AVL or red-black, or
   drop it for a sort.
3. **Pareto caps** — `MAX_FRONT` 16 would start discarding real options on a
   richer network.
4. **Single-threaded server** — fine for one user, not for several.
5. **Tree-cost search bias** — the approximation in
   [Plans and costs](07-plans-and-costs.md) could pick a route whose plan
   cost is not the best.
6. **Linked-list adjacency** — cache misses would start to matter; a vector
   of vectors would win.

None of these affects correctness on the dataset at hand, and each is
written down rather than discovered later.
