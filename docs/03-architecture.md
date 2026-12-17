# 3. Architecture

## The shape of the project

Four layers, each depending only on the ones above it. Nothing lower ever
calls back upwards.

```
          ds/        vector list stack queue heap hashmap bst trie dsu
                     pure data structures, know nothing about chemistry
                                     |
        model        graph.c      molecules + reactions (the hypergraph)
                     plan.c       a finished synthesis plan, DOT export
                                     |
      solvers        dijkstra.c   baseline, deliberately wrong
                     bpath.c      correct single-objective search
                     pareto.c     correct two-objective search
                                     |
    interfaces       main.c       the menu and the command line
                     ui.c         colour, boxes, spinners, progress bars
                     scenarios.c  T1-T5
                     benchmark.c  scaling measurements
```

Two support modules sit beside everything: `util.c` (memory, strings,
folders, timing) and `strbuf.c` (a growable string).

Three modules read input: `loader.c` for CSV, `rxntext.c` for the free-text
format, `smiles.c` for checking SMILES strings.

## Why it is split this way

**The data structures know nothing about chemistry.** `ds/heap.c` stores
`(double key, int value)`. It has never heard of a molecule. That keeps each
one short enough to read in one sitting and makes it obvious that they are
general-purpose — which matters when the point of the exercise is the
structures themselves.

**The model knows nothing about the solvers.** `graph.c` offers molecules,
reactions, two adjacency lists and a reachability check. All three solvers
are built on exactly that surface, which is what makes comparing them fair:
they differ in algorithm, not in what they are allowed to see.

**The solvers know nothing about the interface.** Each returns a plain
struct. `main.c` prints it, the tests assert on it, `benchmark.c` counts it.
No solver knows how its answer will be displayed, which is why the whole
presentation layer could be rewritten without touching one of them.

## How data flows

### Loading

```
data/molecules.csv ─┐
                    ├─> loader.c ──> Graph ──> solvers
data/reactions.csv ─┘                  ^
                                       │
typed in menu 4 ───> rxntext.c ────────┘
```

Both readers build the same `Graph`, so everything downstream is identical
whether the network came from the files or from something you typed.

`loader.c` is strict: an unknown molecule in `reactions.csv` is an error,
because in a curated dataset it means a typo. `rxntext.c` is forgiving: an
unknown molecule is created on the spot as a non-purchasable intermediate,
because you are writing the network as you go.

### Solving

```
Graph + target
   ├─> dijkstra_solve ─> DijkstraResult { verdict, cost, route, makeable }
   ├─> bpath_solve    ─> BPathResult    { reachable, tree_cost, Plan }
   └─> pareto_solve   ─> ParetoResult   { routes[], each with a Plan }
```

Each solver allocates what it needs, fills the result and frees its own
scratch space. The caller frees the result with the matching `*_free`.

### Reporting

```
Result ──> main.c       text on the terminal
       ──> plan.c       output/*.dot  for Graphviz
       ──> pareto.c     output/*.csv  for the chart script
       ──> ui.c         colour, badges and animation on a terminal
```

## Ownership and memory

The rule throughout: **whoever creates a thing frees it.**

- `graph_init` / `graph_free`
- `dijkstra_solve` / `dijkstra_free`
- `bpath_solve` / `bpath_free`
- `pareto_solve` / `pareto_free`
- every structure in `ds/` has `*_init` and `*_free`

Allocation goes through `xmalloc`, `xcalloc` and `xrealloc` in `util.c`,
which print a message and exit if memory runs out. That is a deliberate
simplification: in a program of this size there is no sensible recovery from
a failed allocation, and checking every call would add a branch to every
function for no benefit. It also means the rest of the code can assume
allocation always succeeds, which removes a great deal of noise.

There are no global variables anywhere except the random seed in
`benchmark.c`. Every function takes what it needs as a parameter.

## File-by-file

| File | Lines | What it is for |
|---|---|---|
| `ds/stack.c` | 21 | LIFO, for iterative DFS and bracket matching |
| `ds/list.c` | 27 | Singly linked list, the adjacency lists |
| `ds/vector.c` | 33 | Dynamic array of ints |
| `ds/queue.c` | 46 | Circular FIFO, for BFS and the Pareto worklist |
| `ds/dsu.c` | 46 | Union-Find, counting reaction families |
| `ds/bst.c` | 53 | Binary search tree, alphabetical listing |
| `ds/heap.c` | 62 | Binary min-heap, the priority queue |
| `ds/trie.c` | 62 | Prefix tree, prefix search |
| `ds/hashmap.c` | 83 | String → int, chained; name/SMILES lookup |
| `strbuf.c` | 66 | Growable string |
| `bpath.c` | 85 | **The correct solver** |
| `util.c` | 86 | Safe allocation, string helpers, `mkdir`, timing |
| `smiles.c` | 129 | Bracket and ring checking |
| `benchmark.c` | 131 | Random networks and measurements |
| `scenarios.c` | 132 | T1–T5 |
| `plan.c` | 133 | Post-order plan building, Graphviz export |
| `dijkstra.c` | 150 | Baseline solver and its verdict |
| `loader.c` | 151 | CSV reader |
| `graph.c` | 178 | The hypergraph, BFS reachability, family count |
| `pareto.c` | 223 | Two-objective solver |
| `ui.c` | 238 | Colour, boxes, spinners, progress bars |
| `rxntext.c` | 321 | Free-text network parser and writer |
| `tests/test_main.c` | 392 | 84 checks |
| `main.c` | 426 | The menu and the command line |

About 3,270 lines in total, of which the nine data structures are 433 and
the algorithm that the whole project argues for — `bpath.c` — is **85**.

## Portability

Everything is C11 with no compiler extensions. The places where operating
systems differ are each wrapped once:

| Difference | Where it is handled |
|---|---|
| `mkdir` vs `_mkdir` | `util.c`, `make_dir` |
| `strcasecmp` is not standard | `util.c`, `compare_ignore_case` |
| `isatty`, console colour mode, `Sleep` vs `nanosleep` | `ui.c`, top of the file |
| `rand()` differs between systems | `benchmark.c`, own xorshift generator |
| `.exe`, `del` vs `rm` | `Makefile`, `OS` check |
| MSVC warnings | `CMakeLists.txt` |

`util.c` and `ui.c` are the only files containing an `#ifdef`.

---

Next: [Data structures](04-data-structures.md).
