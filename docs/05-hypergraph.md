# 5. The hypergraph model

## Why an ordinary graph is not enough

An edge in a directed graph joins one vertex to one vertex. To arrive at a
vertex you come from a single predecessor. Every classical graph algorithm
is built on that assumption.

Chemistry breaks it:

```
Salicylic acid  +  Acetic anhydride   ->   Aspirin
```

Aspirin requires **both** reactants at once. Having salicylic acid alone
gets you nothing. This is an **AND over several predecessors**, and no
single edge can express it.

## What a hypergraph is

A hypergraph allows one connection to join a *set* of vertices to another
set. The special case used here is a **B-arc**: many tails, one head.

```
     ordinary edge                  hyperedge (B-arc)

        A ──────> C            A ─┐
                                  ├──[ R ]──> C
                               B ─┘

   "A alone gives C"          "A and B together give C"
```

- **tail** `T(e)` — the reactants, a set
- **head** `h(e)` — the product, a single molecule

A reaction network is a set of molecules plus a set of B-arcs. In this
project every reaction has exactly one product, which keeps the model simple
and matches how a chemist writes a synthesis step. Reactions with several
products are modelled as several reactions.

## How it is stored

```c
typedef struct {
    Molecule *mols;   int n_mols, cap_mols;   /* vertices */
    Reaction *rxns;   int n_rxns, cap_rxns;   /* hyperedges */
    List *uses;       /* uses[m]  = reactions that CONSUME m  (forward star) */
    List *makes;      /* makes[m] = reactions that PRODUCE m  (backward star) */
    HashMap index;    /* name or SMILES -> molecule id */
} Graph;
```

A molecule:

```c
typedef struct {
    char name[64];
    char smiles[128];
    int purchasable;    /* 1 if it can simply be bought */
    double cost;        /* price if purchasable */
    double hazard;      /* how nasty it is to handle */
} Molecule;
```

A reaction:

```c
typedef struct {
    char name[64];
    int reactants[8];   /* MAX_REACTANTS */
    int n_reactants;
    int product;
    double cost;        /* cost of running this step */
    double hazard;      /* environmental cost of this step */
} Reaction;
```

Molecules and reactions are referred to by integer id everywhere. Ids are
array indices, so following one is a single memory access, and every
per-molecule working array in the solvers (`cost[]`, `done[]`, `made_by[]`)
is a plain array indexed the same way.

### The two adjacency lists

Both are needed, and they answer opposite questions:

| List | Question it answers | Who uses it |
|---|---|---|
| `uses[m]` | which reactions consume `m`? | every solver's inner loop |
| `makes[m]` | which reactions produce `m`? | inspection, future backward search |

The solvers search **forwards** — from what you can buy towards the target —
so they ask "now that `m` is available, what does that unlock?", which is
`uses[m]`.

### Why forwards and not backwards

The problem is called retro*synthesis*, so searching backwards from the
target seems natural, and that is how a chemist thinks. The program searches
forwards anyway, because the AND condition is far easier to handle in that
direction.

Going forwards, a reaction becomes available exactly once all of its
reactants are known — a counter reaching zero, checked in O(1). Going
backwards, expanding a reaction produces *several* sub-goals that must all
be solved, and their solutions can share intermediates, so you are managing
a set of open goals rather than a frontier of vertices. The forward search
gives the same answers with a fraction of the machinery.

The result is still read backwards: the plan is reconstructed from the
target by following `made_by[]`, which is where the "retro" view returns.

## Growth and limits

`mols` and `rxns` are dynamic arrays that double when full, so there is no
fixed ceiling on network size — the benchmark builds 50,000 molecules and
78,000 reactions without changing a constant.

The one real limit is `MAX_REACTANTS` (8), a fixed array inside each
`Reaction`. This is deliberate: real reactions have two or three reactants,
eight is generous, and a fixed array keeps `Reaction` a flat value with no
separate allocation per reaction and no extra pointer to chase. Both the CSV
loader and the text parser report a clear error if a reaction exceeds it.

## Memory

For V molecules and R reactions with A total reactant entries:

```
molecules      V x sizeof(Molecule)    ~ 216 bytes each
reactions      R x sizeof(Reaction)    ~ 120 bytes each
adjacency      (A + R) x sizeof(ListNode) + 2V x sizeof(List)
index          ~2V entries
```

All linear in the size of the network. The alternative — a V × R incidence
matrix — is the product of the two, and the benchmark prints both:

| Molecules | Reactions | Adjacency lists | Incidence matrix |
|---|---|---|---|
| 1,000 | 1,569 | 117 KB | 1.5 MB |
| 5,000 | 7,769 | 582 KB | 37 MB |
| 20,000 | 31,117 | 2.3 MB | 594 MB |
| 50,000 | 77,899 | 5.7 MB | 3.6 GB |

The matrix is not merely larger; it stops fitting in memory while the
adjacency lists are still comfortable. This is the clearest argument in the
project for choosing a structure to match the shape of the data: reaction
networks are **sparse**, because a molecule takes part in a handful of
reactions and not in thousands.

## Reachability: `graph_makeable`

Before any costs are considered, it is worth knowing what can be made at
all. This is BFS with the AND condition:

```c
need[r] = number of reactants of r            /* for every reaction */
queue  <- every purchasable molecule
while queue not empty:
    u = pop
    for each reaction r in uses[u]:
        if --need[r] > 0: continue            /* still waiting */
        if product of r not yet makeable:
            mark it, push it
```

Each reaction's counter is decremented once per reactant, so the loop runs
in O(V + A). The result is used to tell *impossible* routes from merely
*incomplete* ones, and to colour unmakeable molecules red in the Graphviz
output and in the molecule listing.

This is the same counter trick as the B-Path search, with costs removed —
which makes it a good place to understand the idea before reading
[Algorithms](06-algorithms.md).

## Reaction families: `graph_count_families`

Union-Find over the network: for every reaction, unite each reactant with
the product. The number of sets left is the number of independent islands.
The dataset has 6. It is a quick sanity check on a network you have just
typed — a surprise jump in the family count usually means a typo created a
molecule that is connected to nothing.

---

Next: [Algorithms](06-algorithms.md).
