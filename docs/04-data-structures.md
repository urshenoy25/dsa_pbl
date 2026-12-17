# 4. Data structures

Nine structures, all written from scratch in `src/ds/`. None of them knows
anything about chemistry — each stores integers or strings and could be
lifted into another project unchanged.

For each one: what it is, how it works, what it costs, where this project
uses it, and what the naive alternative would have cost instead.

| Structure | File | Used for | Key operations |
|---|---|---|---|
| Dynamic array | `vector.c` | growing lists of ids | push O(1)*, index O(1) |
| Linked list | `list.c` | adjacency lists | push O(1) |
| Stack | `stack.c` | iterative DFS, bracket matching | push/pop O(1) |
| Queue | `queue.c` | BFS, Pareto worklist | push/pop O(1)* |
| Binary min-heap | `heap.c` | priority queue for both searches | push/pop O(log n) |
| Hash map | `hashmap.c` | name or SMILES → id | get/put O(1) average |
| Binary search tree | `bst.c` | alphabetical listing | insert/find O(log n) average |
| Trie | `trie.c` | prefix search | O(length of word) |
| Union-Find | `dsu.c` | counting reaction families | ~O(1) |

`*` = amortised.

---

## 4.1 Dynamic array — `ds/vector.c`

### What it is

An array that grows. It holds a pointer, how many items are in it, and how
many it has room for.

```c
typedef struct { int *data; int size; int capacity; } IntVec;
```

### How it works

`vec_push` appends. When `size == capacity` the capacity **doubles** and the
contents are copied to the new block.

```
capacity 4, size 4, push ->  allocate 8, copy 4, append
```

### Why doubling

Because it makes pushing cheap *on average*. Growing by a fixed amount (say
+1 each time) would copy the whole array on every push: pushing n items
would cost 1+2+3+…+n = O(n²). Doubling means a copy happens only at sizes
1, 2, 4, 8, 16 …, and those copies add up to less than 2n in total. So n
pushes cost O(n), i.e. **amortised O(1)** each.

### Operations

| Function | Cost | Notes |
|---|---|---|
| `vec_init` | O(1) | starts empty, allocates nothing |
| `vec_push` | O(1) amortised | doubles when full |
| `vec_contains` | O(n) | linear scan; only used on tiny lists |
| `vec_clear` | O(1) | sets size to 0, keeps the memory |
| `vec_free` | O(1) | |

### Where it is used

The steps of a plan (`Plan.steps`), the reactions on a Dijkstra route, the
Pareto front of a molecule, results from a trie search, and as the storage
inside `Stack`.

---

## 4.2 Singly linked list — `ds/list.c`

### What it is

A chain of nodes, each holding a value and a pointer to the next.

```c
typedef struct ListNode { int value; struct ListNode *next; } ListNode;
typedef struct { ListNode *head; int size; } List;
```

### How it works

`list_push` allocates a node and puts it at the **head**, which is O(1) and
needs no tail pointer. Order is therefore reversed relative to insertion,
which does not matter: an adjacency list is a set.

```
head -> [3] -> [1] -> [0] -> NULL        after pushing 0, 1, 3
```

### Where it is used

The two adjacency lists of the hypergraph, and only there:

- `g->uses[m]` — reactions that **consume** molecule `m`
- `g->makes[m]` — reactions that **produce** molecule `m`

Every solver's inner loop walks `g->uses[u]`.

### Why a linked list here rather than a vector

Honestly, either works, and a vector would have slightly better cache
behaviour. The linked list was chosen because the adjacency lists are built
once and then only ever walked front to back — the access pattern a linked
list is actually good at — and because having one appear in a real role
makes the pointer-manipulation part of the coursework concrete rather than a
toy. The trade-off is stated plainly here rather than hidden:
**a vector of vectors would be marginally faster; the difference does not
show up at this scale.**

### Why not an incidence matrix

A molecules × reactions grid would let you ask "does reaction r use molecule
m?" in O(1). It also costs `n_mols × n_rxns` bytes. The benchmark measures
both: at 50,000 molecules the adjacency lists need about **6 MB**, the
matrix about **3.7 GB**. The matrix also makes "list the reactions that use
m" O(n_rxns) instead of O(degree), which is the operation we actually
perform millions of times.

---

## 4.3 Stack — `ds/stack.c`

### What it is

Last in, first out. Built on top of `IntVec`, so it is about twenty lines.

### How it works

`stack_push` is `vec_push`; `stack_pop` returns the last element and
decrements the size. Nothing is freed on pop, so repeated push/pop cycles do
not reallocate.

### Where it is used — two genuinely different jobs

**1. Iterative depth-first search** (`plan.c`, `pareto.c`).
Building a plan is a DFS over the reactions that make the target. The
obvious implementation is recursion, but a deep network could overflow the
call stack, and recursion makes post-order awkward to control. So the stack
is explicit. See [Plans and costs](07-plans-and-costs.md) for the two-phase
marker trick that produces post-order from one stack.

**2. Bracket matching in SMILES** (`smiles.c`).
This is the textbook stack problem applied to real input. Push every `(`
and `[`; on `)` or `]`, pop and check the kinds match. At the end the stack
must be empty.

```
C C ( = O ) O          stack: [ (        ... then empty       valid
C C ( = O              stack: [ (        at end: not empty    invalid
C C ) = O (            pop on empty                           invalid
```

Why a stack and not a counter: a counter catches `CC(=O` but not
`C[C(]O`, where the kinds are interleaved wrongly. Only a stack remembers
*which* bracket is still open.

---

## 4.4 Queue — `ds/queue.c`

### What it is

First in, first out, stored in a **circular array**.

```c
typedef struct { int *data; int capacity; int front; int size; } Queue;
```

### How it works

`front` is the index of the first item. The back is at
`(front + size) % capacity`. Both ends move forward and wrap around, so
neither operation ever shifts the contents.

```
capacity 8, front 6, size 4

index:   0   1   2   3   4   5   6   7
       [ c | d | . | . | . | . | a | b ]
                                 ^front     order: a b c d
```

When full, `queue_grow` allocates double and **unwraps** the contents back
to index 0.

### Why circular

The simple alternative — keep `front` and `back` as plain indices into a
normal array — leaks memory forever: space before `front` is never reused,
so a queue that has 10 items but has processed a million has a million-entry
array. The other alternative, shifting every element down on each pop, makes
`pop` O(n). The circular array makes both operations O(1) and reuses space.

### Where it is used

**Reachability** (`graph_makeable`). Start with every purchasable molecule
in the queue. Pop one, decrement the counter of every reaction that uses
it, and when a counter reaches zero the product becomes makeable and goes
in the queue. This is BFS with the AND condition built in, and it is the
same counter idea the B-Path search uses — just without costs.

**Pareto worklist** (`pareto_solve`). Molecules whose set of options has
changed, and whose consumers therefore need rechecking.

### Why a queue and not a stack for reachability

For pure reachability either works — both eventually visit everything. A
queue is used because BFS finds things in order of distance from the
starting set, which makes the traversal easy to reason about and to explain,
and because it mirrors the Pareto worklist.

---

## 4.5 Binary min-heap — `ds/heap.c`

### What it is

A priority queue: the smallest key is always available in O(1) and can be
removed in O(log n).

```c
typedef struct { double key; int value; } HeapItem;
typedef struct { HeapItem *items; int size, capacity; } MinHeap;
```

### How it works

A complete binary tree stored in a flat array. For the node at index `i`:

```
parent      (i - 1) / 2
left child   2i + 1
right child  2i + 2
```

The **heap property** is that every node is ≤ both of its children. The
smallest item is therefore always at index 0.

```
            1
          /   \
         3     2        array: [1, 3, 2, 5, 9, 8, 7]
        / \   / \
       5   9 8   7
```

**push** puts the item at the end and *sifts up*: while it is smaller than
its parent, swap. At most the height of the tree, so O(log n).

**pop** takes index 0, moves the last item there, and *sifts down*: while it
is bigger than its smallest child, swap with that child. Also O(log n).

### Where it is used

The frontier of both `dijkstra_solve` and `bpath_solve`: "which unfinished
molecule is cheapest right now?"

### Why a heap

That question is asked once per molecule, and each reaction can add an
answer. Scanning an array for the minimum is O(V) per step, giving O(V²)
overall. The heap makes it O(log V) per step, giving O((V + R) log V). At
50,000 molecules that is the difference between a quick answer and a slow
one — and the benchmark runs 30 queries at each size.

### Lazy deletion instead of decrease-key

Textbook Dijkstra lowers the priority of an item already in the heap. That
requires a `pos[]` array mapping each vertex to its index, maintained by
every swap, plus a `decrease_key` operation — roughly double the code.

This project pushes a **second copy** with the lower cost instead, and skips
any copy that comes out after its molecule is already finished:

```c
int u = heap_pop(&heap).value;
if (done[u]) continue;        /* a stale copy - ignore it */
done[u] = 1;
```

The heap can hold up to R items instead of V, so a pop costs O(log R)
rather than O(log V) — but since R < V², log R < 2 log V, and the overall
bound O((V + R) log V) is unchanged. The structure stays about 60 lines,
and the `done[]` array it relies on had to exist anyway.

---

## 4.6 Hash map — `ds/hashmap.c`

### What it is

A map from a string key to an integer value: molecule name or SMILES → id.

```c
typedef struct HashEntry {
    char *key; int value; struct HashEntry *next;
} HashEntry;
typedef struct { HashEntry **buckets; int n_buckets; int size; } HashMap;
```

### How it works

The **djb2** hash turns the key into a number:

```c
unsigned long h = 5381;
while (*s) h = h * 33 + (unsigned char)*s++;
```

`h % n_buckets` gives the bucket. Collisions — two keys landing in the same
bucket — are handled by **separate chaining**: each bucket holds a linked
list, and lookup walks it comparing keys with `strcmp`.

```
buckets
  0 -> NULL
  1 -> ["Phenol", 1] -> ["O=C=O", 2] -> NULL        two keys collided
  2 -> ["Aspirin", 43] -> NULL
```

### Load factor and rehashing

With n keys in b buckets, the average chain is n/b long. Let that grow and
lookups degrade towards O(n). So when `size > 0.75 × n_buckets` the table
**doubles** and every entry is moved to its new bucket.

The rehash reuses the existing entry nodes — it only relinks them — so no
keys are copied and no memory is allocated beyond the new bucket array.

### Where it is used

`graph.index`, and it is the reason loading is fast. Each molecule is
registered under **both** its name and its SMILES, which is why the dataset
of 49 molecules produces 98 keys, and why you can type either form as a
target.

### Why a hash map

Loading `reactions.csv` resolves every reactant and product by text: 34
reactions × about 3 lookups each. With a linear scan over molecules that is
O(reactions × molecules). With the map it is O(reactions). On the dataset
the difference is invisible; the point is that it stays invisible as the
dataset grows.

### Why chaining rather than open addressing

Open addressing (probing for the next free slot) is more cache-friendly and
avoids one pointer per entry. It also needs tombstones to delete safely, and
its performance collapses as the table fills. Chaining degrades gracefully,
is far easier to get right, and deletion is not needed here at all.

---

## 4.7 Binary search tree — `ds/bst.c`

### What it is

A tree where every node's left subtree holds smaller keys and its right
subtree holds larger ones. Keys here are molecule names, compared
case-insensitively.

```c
typedef struct BstNode {
    char key[64]; int value;
    struct BstNode *left, *right;
} BstNode;
```

### How it works

**Insert** compares with the root and goes left or right, recursively, until
it finds an empty spot. **Find** does the same without inserting.

```
            Phenol
           /      \
      Benzene      Water
       /    \
  aspirin   CO2
```

**In-order traversal** — left subtree, then the node, then the right
subtree — visits the keys in sorted order. That is the whole reason the tree
is here: menu option 2 lists every molecule alphabetically without ever
calling a sort.

### Cost

O(log n) per operation when the tree is balanced, O(n) if it is not. A BST
degenerates into a linked list when keys arrive already sorted. The program
prints `bst_height` next to the listing so you can see the real shape: for
the 49-molecule dataset the height is **12**, against a best case of 6 and a
worst case of 49. That gap is worth noticing — it is the practical cost of
not rebalancing, visible on a dataset this small.

This implementation does **not** self-balance. An AVL or red-black tree
would guarantee O(log n), at the cost of rotation logic that would roughly
triple the file. Since the tree is rebuilt on demand for a display feature,
and the hash map handles every lookup that matters, the simple version is
the right trade — but the limitation is real and is why the height is shown.

### Why a BST and not just sorting an array

Sorting would also work and would be faster in practice. The BST earns its
place by giving sorted order as a property of the structure rather than as a
separate step, and by being the natural place to demonstrate in-order
traversal and tree height. It is the most "coursework" of the nine
structures, and that is stated honestly.

---

## 4.8 Trie (prefix tree) — `ds/trie.c`

### What it is

A tree where the path from the root spells out a word. Each node has one
child slot per possible character.

```c
#define TRIE_CHARS 95      /* printable ASCII, ' ' to '~' */
typedef struct TrieNode {
    struct TrieNode *child[TRIE_CHARS];
    int value;             /* id if a word ends here, else -1 */
} TrieNode;
```

### How it works

Inserting "Ibuprofen" walks `I`, `b`, `u`, … creating nodes as needed, and
stores the id at the final node. Characters are lowercased, so search is
case-insensitive.

```
root -> i -> b -> u -> p -> r -> o -> f -> e -> n   [Ibuprofen]
                                                 \
                                                  _ -> o -> x -> i -> m -> e
                                                              [Ibuprofen_Oxime]
```

`trie_with_prefix` walks down to the end of the prefix and then collects
every id in the subtree below it.

### Cost

Insert and exact lookup are **O(length of the word)** — crucially, *not*
dependent on how many words are stored. A prefix search costs the length of
the prefix plus the size of the subtree, which is proportional to the number
of results.

### Where it is used

Menu option 3, and the "did you mean" suggestion when a target is not
found. Typing `ibu` finds
Ibuprofen, Ibuprofen_Nitrile and Ibuprofen_Oxime.

### Why a trie

Comparing the prefix against every name is O(molecules × prefix length).
The trie does not look at non-matching names at all. For search-as-you-type
that is the right shape, and it is the one job a hash map genuinely cannot
do — a hash of `"ibu"` tells you nothing about `"Ibuprofen"`.

### The cost of the design

95 pointers per node is wasteful: at 8 bytes each that is 760 bytes per
node, nearly all NULL. A map of children, or a ternary search tree, would be
far smaller. For a few hundred molecules the waste is a few hundred
kilobytes and the array gives O(1) child lookup with no hashing, so the
simple version wins here — but on a large chemical database this is the
first structure that would need replacing.

---

## 4.9 Union-Find (disjoint set union) — `ds/dsu.c`

### What it is

Tracks a collection of items partitioned into groups, and answers "are these
two in the same group?" while supporting "merge these two groups".

```c
typedef struct { int *parent; int *rank; int n; int n_sets; } DSU;
```

### How it works

Each group is a tree; the root identifies the group. `parent[i]` points
towards the root, and a root points at itself.

`dsu_find(x)` walks up to the root. `dsu_unite(a, b)` finds both roots and
points one at the other.

Two optimisations make this nearly free:

**Path compression.** After finding the root, point every node visited on
the way directly at it, so the next query is instant.

```
before:  a -> b -> c -> root        after find(a):   a -> root
                                                     b -> root
                                                     c -> root
```

**Union by rank.** Always attach the shorter tree under the taller one, so
trees stay shallow. `rank` is an upper bound on height.

Together they give a cost per operation of O(α(n)) — the inverse Ackermann
function — which is below 5 for any n that could exist. Effectively O(1).

### Where it is used

`graph_count_families`. Union each reaction's reactants with its product;
whatever groups remain are the independent islands of chemistry. The dataset
has **6**: the aspirin/paracetamol network, the ibuprofen routes, the
lidocaine pair, the convergent heterocycle, the blocked taxane and a few
unused reagents.

### Why Union-Find

You could find connected components with BFS or DFS instead, in O(V + E),
which is the same complexity. Union-Find is used because it is incremental —
each reaction merges as it is read, with no second pass and no visited array
— and because it answers "same group?" directly, which is what the question
is. It is also the natural home for the two classic optimisations.

---

## Summary: what each structure buys

| Instead of | We use | And gain |
|---|---|---|
| Linear scan for a molecule, O(n) | Hash map | O(1) lookup, 98 keys over 49 molecules |
| Scanning for the minimum, O(V) | Binary heap | O(log V), so O((V+R) log V) overall |
| Incidence matrix, O(V·R) memory | Adjacency lists | 6 MB instead of 3.7 GB at 50,000 |
| Recursion over the plan | Explicit stack | no stack-overflow risk, post-order control |
| Shifting the queue, O(n) per pop | Circular array | O(1) pop with no wasted space |
| Sorting before display | BST in-order walk | sorted order as a property |
| Comparing every name | Trie | cost of the prefix, not of the dataset |
| Second pass with BFS | Union-Find | components built as the file is read |
| Counting brackets | Stack | catches wrongly interleaved brackets |

---

Next: [The hypergraph model](05-hypergraph.md).
