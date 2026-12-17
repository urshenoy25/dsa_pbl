# 11. Function reference

Every function the project exposes, what it does, and what it costs.
`V` = molecules, `R` = total reactant entries, `n` = items in the structure.

Internal helpers (`static` functions) are listed under their module where
they do something worth knowing about.

---

## util.h — safe allocation and portability

| Function | Does | Cost |
|---|---|---|
| `void *xmalloc(size_t size)` | `malloc`, but prints a message and exits if it fails. Never returns NULL. | O(1) |
| `void *xcalloc(size_t count, size_t size)` | `calloc` with the same guarantee. Memory is zeroed. | O(n) |
| `void *xrealloc(void *ptr, size_t size)` | `realloc` with the same guarantee. | O(n) |
| `void copy_str(char *dst, const char *src, size_t size)` | Copy at most `size-1` bytes and always terminate. Replaces `strncpy`, which may leave the result unterminated. | O(n) |
| `int compare_ignore_case(const char *a, const char *b)` | Case-insensitive compare. `strcasecmp` is POSIX and `_stricmp` is Windows, so neither is portable. | O(n) |
| `int compare_ignore_case_n(const char *a, const char *b, size_t n)` | The same, limited to `n` characters. Used to find HTTP headers. | O(n) |
| `int file_exists(const char *path)` | 1 if the file can be opened for reading. | O(1) |
| `void make_dir(const char *path)` | Create a directory. `_mkdir` on Windows, `mkdir` elsewhere. Silent if it already exists. | O(1) |
| `double now_ms(void)` | Milliseconds of processor time, for the benchmark. | O(1) |

**Why the `x` wrappers:** in a program this size there is no useful recovery
from running out of memory. Making allocation never fail removes a check
from every call site, which is a large simplification across 25 files.

---

## strbuf.h — a growable string

| Function | Does | Cost |
|---|---|---|
| `void sb_init(StrBuf *sb)` | Start an empty string with a 256-byte buffer. | O(1) |
| `void sb_add(StrBuf *sb, const char *text)` | Append text, growing by doubling. | O(len) amortised |
| `void sb_addf(StrBuf *sb, const char *fmt, ...)` | Append formatted text, `printf` style. Tries a 512-byte stack buffer first, formats directly into the string if the result is longer. | O(len) amortised |
| `void sb_free(StrBuf *sb)` | Release the buffer. | O(1) |

Used by `rxntext_format` to write a whole network out without guessing a
size in advance, and by the reaction editor to collect what you type.

---

## ds/vector.h — dynamic array of ints

| Function | Does | Cost |
|---|---|---|
| `void vec_init(IntVec *v)` | Empty, allocates nothing yet. | O(1) |
| `void vec_push(IntVec *v, int value)` | Append; capacity doubles when full. | O(1) amortised |
| `int vec_contains(const IntVec *v, int value)` | Linear search. Only used on very short lists. | O(n) |
| `void vec_clear(IntVec *v)` | Size to 0, keeps the memory for reuse. | O(1) |
| `void vec_free(IntVec *v)` | Release. | O(1) |

---

## ds/list.h — singly linked list

| Function | Does | Cost |
|---|---|---|
| `void list_init(List *l)` | Empty list. | O(1) |
| `void list_push(List *l, int value)` | Insert at the head. Order is therefore reversed, which does not matter for a set. | O(1) |
| `void list_free(List *l)` | Free every node. | O(n) |

Walk one directly: `for (ListNode *n = l.head; n; n = n->next)`.

---

## ds/stack.h — LIFO

| Function | Does | Cost |
|---|---|---|
| `void stack_init(Stack *s)` | Empty stack. | O(1) |
| `void stack_push(Stack *s, int value)` | Push. | O(1) amortised |
| `int stack_pop(Stack *s)` | Pop. **Check `stack_empty` first** — popping an empty stack is undefined. | O(1) |
| `int stack_empty(const Stack *s)` | 1 when empty. | O(1) |
| `void stack_free(Stack *s)` | Release. | O(1) |

---

## ds/queue.h — FIFO over a circular array

| Function | Does | Cost |
|---|---|---|
| `void queue_init(Queue *q)` | Empty queue. | O(1) |
| `void queue_push(Queue *q, int value)` | Append at the back, wrapping around; grows and unwraps when full. | O(1) amortised |
| `int queue_pop(Queue *q)` | Remove from the front. **Check `queue_empty` first.** | O(1) |
| `int queue_empty(const Queue *q)` | 1 when empty. | O(1) |
| `void queue_free(Queue *q)` | Release. | O(1) |

Internal: `queue_grow` doubles the array and copies the contents back to
index 0 in order, undoing the wrap.

---

## ds/heap.h — binary min-heap

| Function | Does | Cost |
|---|---|---|
| `void heap_init(MinHeap *h)` | Empty heap. | O(1) |
| `void heap_push(MinHeap *h, double key, int value)` | Insert and sift up. | O(log n) |
| `HeapItem heap_pop(MinHeap *h)` | Remove and return the smallest key. **Check `heap_empty` first.** | O(log n) |
| `int heap_empty(const MinHeap *h)` | 1 when empty. | O(1) |
| `void heap_free(MinHeap *h)` | Release. | O(1) |

Internal: `sift up` moves a new item towards the root while it is smaller
than its parent; `sift down` moves the replacement root down while it is
bigger than its smallest child.

There is no `decrease_key` — see [lazy deletion](04-data-structures.md#45-binary-min-heap--dsheapc).

---

## ds/hashmap.h — string to int

| Function | Does | Cost |
|---|---|---|
| `void hashmap_init(HashMap *m)` | 16 empty buckets. | O(1) |
| `void hashmap_put(HashMap *m, const char *key, int value)` | Insert, or update if the key exists. Copies the key. Rehashes when load passes 0.75. | O(1) average |
| `int hashmap_get(const HashMap *m, const char *key)` | Look up; **-1** if absent. | O(1) average |
| `void hashmap_free(HashMap *m)` | Free every key and node. | O(n) |

Internal: `hash_string` is djb2 (`h = h * 33 + c`). `rehash` doubles the
bucket count and relinks existing nodes without copying any keys.

---

## ds/bst.h — binary search tree

| Function | Does | Cost |
|---|---|---|
| `BstNode *bst_insert(BstNode *root, const char *key, int value)` | Insert. **Returns the new root** — always assign: `root = bst_insert(root, …)`. Duplicate keys update the value. | O(log n) average, O(n) worst |
| `int bst_find(const BstNode *root, const char *key)` | Look up; -1 if absent. Case-insensitive. | O(log n) average |
| `void bst_inorder(const BstNode *root, IntVec *out)` | Append every value in alphabetical key order. | O(n) |
| `int bst_height(const BstNode *root)` | Height, to show how balanced the tree is. | O(n) |
| `void bst_free(BstNode *root)` | Free the tree. | O(n) |

Not self-balancing. Keys are capped at 64 characters.

---

## ds/trie.h — prefix tree

| Function | Does | Cost |
|---|---|---|
| `TrieNode *trie_create(void)` | One empty node. Also used internally for children. | O(1) |
| `void trie_insert(TrieNode *root, const char *word, int value)` | Store a word, creating nodes as needed. Case-insensitive; characters outside printable ASCII are skipped. | O(length) |
| `int trie_find(const TrieNode *root, const char *word)` | Exact lookup; -1 if the word is absent or is only a prefix. | O(length) |
| `void trie_with_prefix(const TrieNode *root, const char *prefix, IntVec *out)` | Append every value whose word starts with the prefix. | O(prefix + results) |
| `void trie_free(TrieNode *root)` | Free the whole tree. | O(nodes) |

---

## ds/dsu.h — union-find

| Function | Does | Cost |
|---|---|---|
| `void dsu_init(DSU *d, int n)` | `n` items, each in its own set. | O(n) |
| `int dsu_find(DSU *d, int x)` | The root of `x`'s set, compressing the path on the way. | ~O(1) |
| `void dsu_unite(DSU *d, int a, int b)` | Merge two sets, shorter tree under taller. Decrements `n_sets`. | ~O(1) |
| `void dsu_free(DSU *d)` | Release. | O(1) |

Read `d.n_sets` for the number of groups remaining.

---

## graph.h — the reaction network

| Function | Does | Cost |
|---|---|---|
| `void graph_init(Graph *g)` | Empty network with an initialised index. | O(1) |
| `void graph_free(Graph *g)` | Free molecules, reactions, both adjacency lists and the index. | O(V + R) |
| `int graph_add_molecule(Graph *g, const char *name, const char *smiles, int purchasable, double cost, double hazard)` | Add a molecule and index it under both name and SMILES. `smiles` may be NULL to reuse the name. **Returns the existing id if the name is already known**, so it is safe to call repeatedly. | O(1) average |
| `int graph_add_reaction(Graph *g, const char *name, const int *reactants, int n_reactants, int product, double cost, double hazard)` | Add a reaction and link it into `uses[]` and `makes[]`. Returns -1 if there are no reactants, more than `MAX_REACTANTS`, or an id is out of range. | O(reactants) |
| `int graph_find(const Graph *g, const char *name_or_smiles)` | Molecule id, or -1. Either identifier works. | O(1) average |
| `void graph_add_alias(Graph *g, int id, const char *alias)` | Register another identifier for a molecule; also fills in its SMILES if it had none. | O(1) average |
| `int graph_makeable(const Graph *g, char *makeable)` | Fill `makeable[0..n_mols-1]` with 1 where the molecule can really be produced, honouring the AND condition. Returns how many. **The caller provides the array.** | O(V + R) |
| `int graph_count_families(const Graph *g)` | Number of independent sub-networks, via union-find. | O(V + R) |
| `void graph_print_summary(const Graph *g)` | Print counts, makeable total, families and hash statistics. | O(V + R) |
| `void graph_print_reaction(const Graph *g, int rxn_id)` | Print one reaction as `name: A + B -> C (cost, hazard)`. | O(reactants) |

---

## loader.h — CSV

| Function | Does | Cost |
|---|---|---|
| `int load_network(Graph *g, const char *molecules_csv, const char *reactions_csv)` | Load both files into `g`. 0 on success, -1 on error with a message naming the file and line. | O(V + R) |

Internal: `split_csv` handles quoted fields and `""` escapes in place;
`trim` strips whitespace and CR; `next_line` skips blanks and `#` comments.

---

## rxntext.h — the free-text format

| Function | Does | Cost |
|---|---|---|
| `void notes_init(ParseNotes *notes)` | Empty note list. | O(1) |
| `void notes_free(ParseNotes *notes)` | Release. | O(1) |
| `int notes_error_count(const ParseNotes *notes)` | How many notes are errors rather than warnings. | O(n) |
| `int rxntext_parse(Graph *g, const char *text, ParseNotes *notes)` | Add everything in `text` to `g`; returns reactions added. Bad lines are skipped and recorded, so the rest still loads. `notes` may be NULL. | O(length) |
| `void rxntext_format(const Graph *g, StrBuf *out)` | Write `g` back out in the same format: `mol` lines, then `buy`, then reactions. | O(V + R) |

Internal, and the interesting part:

- `find_outside_brackets(s, c)` — find `c` ignoring anything inside `( )` or
  `[ ]`. This is what stops `[NH4+]` being split on its `+`.
- `find_arrow` — the same idea for `->` and `>>`.
- `resolve` — look a molecule up, creating it if new, and warn if it looks
  like broken SMILES.
- `parse_mol`, `parse_buy`, `parse_reaction`, `parse_costs` — one per line
  kind.

---

## smiles.h — SMILES checking

| Function | Does | Cost |
|---|---|---|
| `SmilesCheck smiles_check(const char *text)` | Check brackets (with a `Stack`), ring-digit pairing and the character set. Returns `{ok, atoms, message}`. | O(length) |
| `int smiles_looks_like(const char *text)` | 1 when the text is written like SMILES rather than like a chemical name. Requires both structural characters *and* that every letter outside brackets spells an organic-subset atom. | O(length) |

Internal: `is_smiles_char` is the character set; `only_organic_subset` is
the letter test that separates `CC(=O)O` from `1-(4-Isobutylphenyl)ethanol`.

---

## ui.h — terminal presentation

Everything here is inert when the output is not a terminal. See
[The terminal interface](09-terminal.md).

| Function | Does |
|---|---|
| `void ui_init(void)` | Detect whether stdout is a terminal, honour `NO_COLOR`, enable colour and UTF-8 on Windows, then fill in the colour constants. Call once. |
| `int ui_fancy(void)` | 1 when colour and animation are on. |
| `UI_RESET`, `UI_BOLD`, `UI_DIM`, `UI_RED`, `UI_GREEN`, `UI_YELLOW`, `UI_BLUE`, `UI_CYAN`, `UI_GREY` | Escape codes, or **empty strings** when colour is off, so they are always safe to print. |
| `void ui_clear(void)` | Clear the screen. |
| `void ui_banner(const char *title, const char *subtitle)` | The boxed title. |
| `void ui_rule(const char *caption)` | A divider; `NULL` for a plain line. |
| `void ui_heading(const char *text)` | A bold section heading. |
| `void ui_badge(const char *text, const char *colour)` | `[ EXECUTABLE ]`. |
| `void ui_key_value(const char *key, const char *fmt, ...)` | An aligned `label  value` line. |
| `void ui_note(const char *fmt, ...)` | A dim explanatory line. |
| `void ui_error(const char *fmt, ...)` | A red line with a cross. |
| `void ui_sleep_ms(int ms)` | Sleep; does nothing when not fancy. |
| `void ui_spin(const char *label)` | Start a spinner. |
| `void ui_spin_tick(void)` | Advance it one frame. |
| `void ui_spin_end(const char *result)` | Finish, leaving a tick and the label. |
| `void ui_spin_clear(void)` | Finish, erasing the line. |
| `void ui_progress(const char *label, int done, int total)` | Draw a self-overwriting progress bar. |
| `void ui_progress_end(void)` | Erase it. |
| `void ui_reveal(void)` | The short pause between plan steps. |
| `void ui_pause(void)` | "press Enter to continue"; returns at once when not interactive. |
| `int ui_prompt(const char *prompt, char *buffer, int size)` | Print a prompt and read a line, stripping the newline. 0 at end of input. |

---

## plan.h — synthesis plans

| Function | Does | Cost |
|---|---|---|
| `void plan_init(Plan *p)` | Empty plan, zero cost and hazard. | O(1) |
| `void plan_free(Plan *p)` | Release the step list. | O(1) |
| `void plan_build(const Graph *g, int target, const int *made_by, Plan *p)` | Build the plan from `made_by[]` by iterative post-order DFS: steps in runnable order, each molecule counted **once**. | O(V + R) |
| `void plan_print(const Graph *g, const Plan *p)` | Print the numbered steps. | O(steps) |
| `void export_dot(const Graph *g, const IntVec *reactions, int target, const char *makeable, const char *filename)` | Write the reactions as a Graphviz file. Molecules are ellipses, reactions boxes. `makeable` may be NULL; when given, unmakeable molecules are drawn red. | O(V + steps) |

---

## dijkstra.h — the baseline

| Function | Does | Cost |
|---|---|---|
| `const char *route_verdict_text(RouteVerdict v)` | A sentence for `executable` / `incomplete` / `impossible`. | O(1) |
| `void dijkstra_solve(const Graph *g, int target, DijkstraResult *res)` | Run flattened Dijkstra, rebuild the route, and judge it. | O((V + R) log V) |
| `void dijkstra_print(const Graph *g, const DijkstraResult *res)` | Print cost, verdict and steps, flagging problem reactants. | O(steps) |
| `void dijkstra_free(DijkstraResult *res)` | Release the route and the `makeable` array. | O(1) |

```c
typedef struct {
    int reachable;          /* a path to the target was found */
    RouteVerdict verdict;   /* executable / incomplete / impossible */
    double cost;            /* what Dijkstra claims - often too low */
    IntVec route;           /* reactions in synthesis order */
    char *makeable;         /* per molecule, from graph_makeable */
} DijkstraResult;
```

Internal: `judge_route` walks the route with a `have[]` set to decide the
verdict.

---

## bpath.h — the correct solver

| Function | Does | Cost |
|---|---|---|
| `void bpath_solve(const Graph *g, int target, BPathResult *res)` | Shortest B-hyperpath: a reaction fires only once all its reactants are finalised. Builds the plan if the target is reachable. | O((V + R) log V) |
| `void bpath_print(const Graph *g, const BPathResult *res)` | Print plan cost, tree cost, hazard and steps. | O(steps) |
| `void bpath_free(BPathResult *res)` | Release the plan. | O(1) |

```c
typedef struct {
    int reachable;
    double tree_cost;   /* additive, shared intermediates counted per use */
    Plan plan;          /* the real plan, each intermediate paid once */
} BPathResult;
```

---

## pareto.h — two objectives

| Function | Does | Cost |
|---|---|---|
| `void pareto_solve(const Graph *g, int target, ParetoResult *res)` | Label-correcting search keeping a non-dominated front per molecule. Routes come back sorted by cost. | bounded by `MAX_FRONT` |
| `void pareto_print(const Graph *g, const ParetoResult *res)` | Print the front as a table, marking cheapest and greenest. | O(routes) |
| `void pareto_export_csv(const Graph *g, const ParetoResult *res, const char *filename)` | Write `route,cost,hazard,steps,final_reaction`. | O(routes) |
| `void pareto_free(ParetoResult *res)` | Free every route's plan. | O(routes) |

```c
typedef struct { double cost, hazard; Plan plan; } ParetoRoute;
typedef struct { ParetoRoute *routes; int n; } ParetoResult;
```

Internal: `covers` is the dominance test; `front_add` prunes and inserts;
`pool_add` appends to the immutable label pool; `label_to_plan` rebuilds a
plan by following parent labels.

---

## scenarios.h — T1 to T5

| Function | Does | Cost |
|---|---|---|
| `int scenario_run(int id, int verbose)` | Build, solve and check scenario 1–5. With `verbose`, prints everything and writes `.dot` files. Returns 1 on pass. | O(1) |
| `int scenarios_run_all(void)` | Run all five with output; returns how many passed. | O(1) |

---

## benchmark.h

| Function | Does | Cost |
|---|---|---|
| `void benchmark_run(const char *csv_path)` | Build random networks at four sizes, run 30 queries each, print and save timings, verdict rates and memory. | minutes at the top size |

Internal: `rng` is xorshift32 so results match on every platform;
`build_random` lays molecules out so reactions always go from lower to
higher ids, and makes dead-end reactions cheap to tempt the baseline.

---

## main.c — entry point

Internal, but these are what the menu calls:

| Function | Does |
|---|---|
| `find_data_dir` | Locate `data/` in `.`, `..` or `../..` |
| `load_from_dir` | Load both CSVs from a folder |
| `safe_filename` | Turn a target name into a safe filename |
| `plan_target` | Run all three solvers on one target, print, export |
| `list_molecules` | Alphabetical listing via a BST |
| `search_prefix` | Prefix search via a trie |
| `run_demo` | Scenarios, six targets, benchmark |
| `write_your_own` | The reaction editor: type a network and solve it |
| `suggest` | "Did you mean?" via the trie after a failed lookup |
| `show_help` | The About screen |
| `menu` | The interactive loop |

### Command line

```
retrosyn                    the interactive menu
retrosyn --query NAME       plan one target
retrosyn --scenarios        T1-T5, exit code 0 if all pass
retrosyn --benchmark        scaling measurements
retrosyn --demo             everything
retrosyn --data DIR         read the CSVs from DIR
```

---

Next: [Design decisions](12-design-decisions.md).
