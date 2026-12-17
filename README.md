# Retrosynthesis Pathway Optimizer

**Data Structures and Algorithms — course project**

Given a target molecule (say Aspirin) and a list of known chemical reactions,
the program works out how to build that molecule from chemicals you can
actually buy, and what the cheapest and the greenest ways of doing it are.

The project exists to show one specific thing: **ordinary shortest-path
search gives wrong answers here**, because a reaction needs *all* of its
reactants at once, not just one of them. Three solvers are implemented so the
difference can be measured:

| Solver | Idea | Correct? |
|---|---|---|
| Flattened Dijkstra | treat `A + B -> P` as two separate edges `A -> P`, `B -> P` | **No** — see the two failure modes below |
| B-Path search | a reaction fires only once *every* reactant is ready | Yes |
| Pareto B-Path | keep all cost/hazard trade-offs instead of one best cost | Yes, and shows the green alternatives |

Flattening fails in two different ways, and the program reports them
separately:

- **impossible** — the route uses a reactant that can never be bought or
  made. Dijkstra reached the product through one reactant and never checked
  the others.
- **incomplete** — every reactant *is* obtainable, but the answer is a single
  path, so it leaves out the steps that make its own reactants. The route
  cannot be run as printed and its cost is too low.

In the benchmark these two account for **90–100% of everything Dijkstra
returns**; at 50,000 molecules not one of its routes is usable as given.
B-Path returns neither kind.

---

## Build and run

Needs only a C compiler (C11). Nothing else is required; Python and Graphviz
are optional and used only for pictures.

### Linux / macOS

```bash
make
./retrosyn
```

### Windows (MinGW / MSYS2)

```bash
mingw32-make
retrosyn.exe
```

### Any platform, with CMake (also Visual Studio)

```bash
cmake -S . -B build
cmake --build build
```

Run `ctest --test-dir build` for the test suite. The program looks for the
`data/` folder next to it or one level up, so running it from `build/` works
too.

### The menu

Just run it:

```bash
./retrosyn
```

```
╭──────────────────────────────────────────────────────────────╮
│  RETROSYNTHESIS PATHWAY OPTIMIZER                            │
│  hypergraph search over a chemical reaction network          │
╰──────────────────────────────────────────────────────────────╯
  Molecules      49  (25 purchasable)
  Reactions      34
  Makeable       45 of 49   (BFS with a queue)
  Families       6   (Union-Find)
  Hash map       98 keys in 256 buckets

   1  Plan a synthesis         all three solvers on one target
   2  Browse molecules         alphabetical, via a BST
   3  Search by prefix         via a Trie
   4  Write your own network   type reactions and solve them
   5  Boundary scenarios       T1-T5, where Dijkstra fails
   6  Benchmark                timing and memory at scale
   7  Full demo                everything, end to end
   8  About
   0  Quit
```

Option **4** is the interesting one: type your own reactions, as names or
as SMILES, finish with a `.` on its own line, and solve them immediately.

Colour, spinners and progress bars are on when you are at a terminal and
**switch themselves off** when the output is piped into a file, so
`./retrosyn --demo > report.txt` gives clean plain text with ASCII
fallbacks and no escape codes. Setting `NO_COLOR` also turns them off.

### Command line

```bash
./retrosyn                   # the menu
./retrosyn --query Aspirin   # plan one target
./retrosyn --scenarios       # the five boundary cases T1-T5
./retrosyn --benchmark       # timing and memory on random networks
./retrosyn --demo            # everything above
./retrosyn --data path/to/dir
```

```bash
make test
```

### Pictures (optional)

```bash
python3 viz/plot_results.py
```

Converts the `.dot` files in `output/` to PNG with Graphviz (if `dot` is
installed) and plots the Pareto fronts and benchmark with matplotlib.

---

## Data structures used

Every structure is written from scratch in `src/ds/`, each one in a small
pair of `.h` / `.c` files.

| Structure | File | Used for | Cost |
|---|---|---|---|
| Dynamic array | `ds/vector.c` | lists of ids that grow | push O(1) amortised |
| Singly linked list | `ds/list.c` | adjacency lists of the graph | push O(1) |
| Stack | `ds/stack.c` | iterative DFS when building a plan | push/pop O(1) |
| Queue (circular) | `ds/queue.c` | BFS reachability, Pareto worklist | push/pop O(1) |
| Binary min-heap | `ds/heap.c` | priority queue for both searches | push/pop O(log n) |
| Hash map (chaining) | `ds/hashmap.c` | name or SMILES -> molecule id | get/put O(1) average |
| Binary search tree | `ds/bst.c` | listing molecules alphabetically | insert/find O(log n) average |
| Trie | `ds/trie.c` | "find molecules starting with ibu" | O(length of word) |
| Union-Find (DSU) | `ds/dsu.c` | counting independent reaction families | almost O(1) |
| Directed hypergraph | `graph.c` | the reaction network itself | O(V + R) memory |
| Stack (again) | `smiles.c` | checking brackets in SMILES strings | O(length) |

Why these and not the simple alternatives:

- **Hash map over a linear scan.** Loading the dataset does one lookup per
  reactant. Linear search would make loading O(molecules x reactants).
- **Heap over scanning for the minimum.** Dijkstra and B-Path pick the
  cheapest unfinished molecule in every step: O(log V) instead of O(V).
- **Adjacency lists over an incidence matrix.** The benchmark prints both:
  at 50,000 molecules the lists need about 6 MB, the matrix about 3.7 GB.
- **Trie over comparing every name.** Prefix search costs only the length of
  what you typed, regardless of how many molecules exist.
- **BST** gives sorted order for free with an in-order walk, no sorting step.

### Avoiding "decrease-key"

A textbook Dijkstra needs a heap that can lower the priority of an element
already inside it, which requires tracking each item's position. This project
uses **lazy deletion** instead: push the molecule again with its new lower
cost and ignore any copy that comes out after the molecule is already
finished (the `done[]` check). Same complexity, far less code.

---

## How the algorithms work

### Flattened Dijkstra (the baseline that is wrong)

`src/dijkstra.c`. Pretend each reaction is a set of ordinary edges, one per
reactant, and run plain Dijkstra from the molecules you can buy. Reaching
the product needs only *one* reactant, so the solver happily picks a reaction
whose other reactant does not exist.

After the search, `judge_route()` walks the route in order keeping a `have[]`
set of what is bought or already made, and returns one of three verdicts:
`ROUTE_EXECUTABLE`, `ROUTE_INCOMPLETE` or `ROUTE_IMPOSSIBLE`. The middle one
matters: a path can never describe two branches joining, so as soon as a
target needs a convergent synthesis, Dijkstra's answer is missing steps even
when nothing is strictly unobtainable.

### B-Path search (the fix)

`src/bpath.c`. Each reaction keeps a counter `need[r]` of reactants that are
not finalised yet. Finalising a molecule decrements the counter of every
reaction that consumes it, and a reaction fires only when its counter hits
zero:

```
cost(product) = reaction cost + sum of the costs of all reactants
```

The `done[]` array both guards against cycles (`A -> B -> A`) and makes the
search finish in one pass per molecule.

### Pareto search (the extension)

`src/pareto.c`. Each molecule keeps a *front*: the set of (cost, hazard)
options where none is both cheaper and safer than another. When a reaction
fires, every combination of its reactants' options is tried, dominated
options are dropped, and if the front changed the product goes back on the
queue. For Aspirin this returns six genuinely different routes, from cheap
and toxic (acetic anhydride) to expensive and clean (biocatalytic lipase).

### Tree cost vs. plan cost

The search adds reactant costs up, so an intermediate used by two branches is
counted twice. The final plan (`src/plan.c`) walks the route with a DFS and a
`seen[]` array so each step is paid for once. For the convergent test target
the search cost is 36.20 but the real plan costs **24.30** — both numbers are
printed.

---

## The five boundary cases

`./retrosyn --scenarios`, source in `src/scenarios.c`.

| | Case | Dijkstra | B-Path |
|---|---|---|---|
| T1 | Cheap reaction needs an unavailable co-reactant | **impossible** — picks it anyway | rejects it, uses the valid route (12.50) |
| T2 | Reversible reaction `A <-> B` | **executable** — terminates | terminates, 8.00 (cycle guard) |
| T3 | Target nothing produces | unreachable | unreachable |
| T4 | One reactant can never be made | **impossible** — still claims a route | correctly says no plan exists |
| T5 | Two branches share an intermediate | **incomplete** — claims 8.00, misses a step | tree cost 14.00, real plan cost 9.00 |

T2 is the control: it is the one case where flattening is harmless, because
the route is a straight chain with no co-reactants and nothing to converge.

---

## Project layout

```
docs/        full written documentation - start at docs/README.md
src/ds/      the data structures (vector, list, stack, queue, heap,
             hashmap, bst, trie, dsu)
src/         graph.c      reaction network (hypergraph)
             loader.c     CSV reader
             rxntext.c    free-text reaction parser (type your own)
             smiles.c     SMILES bracket / ring checker
             plan.c       build a synthesis plan + Graphviz export
             dijkstra.c   baseline solver
             bpath.c      correct solver
             pareto.c     cost vs. hazard solver
             scenarios.c  T1-T5
             benchmark.c  scaling measurements
             ui.c         colour, boxes, spinners, progress bars
             strbuf.c     growable string used to build replies
             util.c       memory, strings, folders, timing
             main.c       menu and command line
tests/       test_main.c  unit tests for everything
data/        molecules.csv, reactions.csv
viz/         plot_results.py
output/      created at run time (.dot, .csv, .png)
```

Full documentation — every term, every function and the reasoning behind
each design choice — is in [docs/](docs/README.md).

## Writing your own reactions

Menu option 4 (and `rxntext.c`) accepts a small plain-text format:

```
mol Phenol Oc1ccccc1                      a molecule with a name and a SMILES
buy Phenol 1.8 4.0                        something you can purchase: cost, hazard
Kolbe: Phenol + CO2 -> Salicylic_Acid @ 1.8 1.2      a named reaction
Oc1ccccc1 + O=C=O >> O=C(O)c1ccccc1O      SMILES throughout; ">>" also works
```

Molecules may be written as a name or as SMILES, and anything the parser has
not seen before is created automatically as a non-purchasable intermediate,
so you can type a brand-new network and solve it straight away. Costs after
`@` are optional and default to `1.0 1.0`.

A `+`, `@` or `-` inside `[ ]` or `( )` belongs to the SMILES and is not
treated as a separator, so `[NH4+]` and `C[C@H](N)C` parse correctly.

## Data format

`data/molecules.csv`

```
smiles,name,purchasable,buy_cost,buy_hazard
Oc1ccccc1,Phenol,1,1.8,4.0
```

`data/reactions.csv` — reactants are separated by `;` and may be given as a
name or a SMILES string:

```
rxn_id,name,reactants,product,reaction_cost,green_hazard,yield_pct,solvent_class
R02,Aspirin_Classic_Ac2O,Salicylic_Acid;Acetic_Anhydride,Aspirin,1.2,5.5,92,Acetic_Acid
```

Columns after `green_hazard` are ignored. Blank lines and lines starting with
`#` are skipped, and both Unix and Windows line endings are accepted, so you
can edit the files in Excel and add your own molecules.

## Portability notes

- Plain C11, no compiler extensions and no POSIX-only calls.
- `mkdir` and timing are wrapped in `src/util.c` (`_mkdir` on Windows,
  `mkdir` elsewhere).
- The benchmark uses its own xorshift random generator, so the numbers are
  identical on every platform instead of depending on the system `rand()`.
- Tested with GCC on Linux, cross-compiled for Windows with MinGW-w64, and
  built with CMake. No fixed size limits: everything grows as needed.
