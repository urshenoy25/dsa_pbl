# 6. Algorithms

Three solvers over the same `Graph`. The first is deliberately wrong, the
second fixes it, the third extends it to two objectives.

All three search **forwards**: they start from everything you can buy and
work towards the target. See [The hypergraph model](05-hypergraph.md) for
why forwards is easier than backwards.

---

## 6.1 Baseline — flattened Dijkstra (`src/dijkstra.c`)

### The idea

Pretend the hypergraph is an ordinary graph. A reaction `{A, B} -> C`
becomes two independent edges `A -> C` and `B -> C`, each weighted with the
reaction's cost. Then run textbook Dijkstra from the purchasable molecules.

The flattening is never materialised; it is implicit in the inner loop,
which walks `uses[u]` and relaxes the product without ever looking at the
other reactants.

### The code

```c
for every molecule m:
    dist[m] = INF
    if m is purchasable:
        dist[m] = price of m
        heap_push(dist[m], m)

while heap not empty:
    u = heap_pop().value
    if done[u]: continue             /* stale copy from lazy deletion */
    done[u] = 1
    if u == target: break

    for each reaction r in uses[u]:
        d = dist[u] + r.cost         /* <-- the other reactants are ignored */
        if d < dist[r.product]:
            dist[r.product] = d
            via_rxn[r.product] = r
            via_mol[r.product] = u
            heap_push(d, r.product)
```

The single line `d = dist[u] + r.cost` is the entire bug. It charges for one
reactant and takes the co-reactants for free, and it does not care whether
they exist.

### Reconstructing the route

`via_rxn` and `via_mol` form a chain back to a purchasable molecule. Walk it
from the target and reverse it to get synthesis order. Because it is a
*chain*, it can hold only one reactant per step — the structural reason it
cannot describe a convergent synthesis.

### Judging the route: `judge_route`

Rather than just reporting a number, the program grades its own answer. It
walks the route in order holding a set `have[]` of everything bought or
produced by an earlier step:

```c
for each step in route:
    for each reactant m of the step:
        if not makeable[m]:   verdict = IMPOSSIBLE
        else if not have[m]:  verdict = INCOMPLETE
    have[product of step] = 1
```

| Verdict | Meaning |
|---|---|
| `ROUTE_EXECUTABLE` | A complete plan: every step is listed and every reactant is ready when needed. |
| `ROUTE_INCOMPLETE` | Every reactant is obtainable, but steps that make them are missing, so the quoted cost is too low. |
| `ROUTE_IMPOSSIBLE` | Some reactant can never be bought or made. The plan cannot be run at all. |

`makeable[]` comes from `graph_makeable` — real reachability under the AND
condition, which Dijkstra itself never computed.

### A third, quieter error

Even a route judged `executable` can be priced wrongly. Type a one-step
esterification where both reactants are purchasable and nothing is missing,
yet Dijkstra claims 2.90 where the true cost is 3.90 — it paid for the
ethanol but not for the acetic acid. The program says so explicitly when it
happens. The verdict is about *runnability*; the cost is wrong whenever a
reaction has more than one reactant.

### Complexity

O((V + R) log V), where V is molecules and R is total reactant entries. Each
molecule is finalised once; each reactant entry relaxes one product at most
once; each push or pop is O(log V).

---

## 6.2 Proposed — B-Path (`src/bpath.c`)

### The idea

Keep Dijkstra's shape — always expand the cheapest unfinished molecule — but
let a reaction fire only when **all** of its reactants are finalised, and
charge for all of them.

### The counter

Give every reaction a counter of reactants not yet finalised:

```c
need[r] = r.n_reactants
```

Whenever a molecule is finalised, decrement the counter of every reaction
that consumes it. When a counter reaches zero, every reactant is known and
the reaction may fire.

```c
for each reaction r in uses[u]:
    if --need[r] > 0: continue;        /* the AND condition */

    double c = r.cost;
    for each reactant m of r:
        c += cost[m];                  /* pay for all of them */

    if (!done[r.product] && c < cost[r.product]) {
        cost[r.product] = c;
        made_by[r.product] = r;
        heap_push(c, r.product);
    }
```

Three differences from the baseline, each load-bearing:

1. `if (--need[r] > 0) continue;` — the AND gate.
2. The loop over all reactants when computing `c` — honest pricing.
3. `!done[r.product]` — never overwrite a molecule already finalised.

### Why the counter is correct

A counter reaches zero exactly once, at the moment its last reactant is
finalised. Because the heap finalises molecules in order of increasing cost,
every reactant's cost is final when it is read, so `c` is correct the first
time it is computed — the same argument that makes Dijkstra correct, lifted
to sets of predecessors.

### The cycle guard

Reaction networks contain reversible pairs (`A -> B` and `B -> A`). The
`done[]` array stops a molecule being expanded twice, so a cycle is walked
at most once and the search always terminates. Scenario **T2** exists purely
to check this.

### Unreachable targets

If the target never comes out of the heap, `done[target]` stays 0 and the
answer is "no plan exists". This is strictly stronger than Dijkstra's
answer: in **T4** Dijkstra confidently returns a route for a target that
cannot be made, while B-Path correctly reports that nothing can be done —
the reaction's counter never reaches zero because `U` is never finalised.

### Complexity

O((V + R) log V), the same as the baseline. This is the headline result: the
correct algorithm is **not** asymptotically more expensive than the wrong
one. Each counter is decremented once per reactant entry over the whole run,
which is O(R) in total; everything else matches Dijkstra. In the benchmark
B-Path is consistently *faster* in wall-clock terms, because the AND gate
prunes reactions that Dijkstra happily relaxes.

### Two costs

`bpath_solve` reports both:

- `tree_cost` — what the search computed, `cost[target]`;
- `plan.cost` — the real cost of the finished plan.

They differ when an intermediate is shared. See
[Plans and costs](07-plans-and-costs.md).

---

## 6.3 Innovation — Pareto search (`src/pareto.c`)

### The problem with one number

Collapsing cost and hazard into one score — say `cost + 2 × hazard` — forces
a weighting on the chemist before they have seen the options, and different
weightings produce different winners. Better to present every route that is
not beaten outright.

### Dominance

Route A **dominates** route B when A is at least as good on both objectives:

```c
a.cost <= b.cost && a.hazard <= b.hazard
```

The **Pareto front** is the set of routes dominated by nothing. For aspirin
it has six members, from cheap-and-toxic to expensive-and-clean.

### Labels and fronts

Instead of one best cost per molecule, each molecule keeps a *front*: a list
of non-dominated options, called **labels**.

```c
typedef struct {
    double cost, hazard;
    int mol;
    int rxn;                     /* -1 means bought */
    int parent[MAX_REACTANTS];   /* which label was used for each reactant */
} Label;
```

Every label is appended to a single **pool** that only ever grows. Fronts
hold *indices* into that pool. This matters: a label can be pushed out of a
front by a better one, but routes already referring to it must still be
reconstructable, so labels are never deleted or reused. (An earlier version
reused slots and could rebuild the wrong route; keeping the pool immutable
removes the whole class of bug.)

### The search

A **label-correcting** search driven by a queue, not a heap. With two
objectives there is no single "cheapest next" to finalise, so molecules are
revisited whenever their front changes.

```c
seed: every purchasable molecule gets one label, and goes in the queue

while queue not empty:
    u = pop
    for each reaction r in uses[u]:
        if any reactant has an empty front: skip        /* AND condition */

        for every combination of one label per reactant:
            build a combined label:
                cost   = r.cost   + sum of the chosen labels' costs
                hazard = r.hazard + sum of the chosen labels' hazards
            try to add it to the product's front

        if the product's front changed and it is not queued:
            push the product
```

Combinations are enumerated odometer-style: increment the last index, carry
when it wraps.

```c
int i = k - 1;
while (i >= 0 && ++idx[i] == front[reactants[i]].size) idx[i--] = 0;
if (i < 0) break;
```

`front_add` does three things: reject the new label if an existing one
dominates it, drop existing labels the new one dominates, then append.

### Keeping it finite

The cross-product can explode: a reaction with 3 reactants each holding 10
labels generates 1,000 candidates. Two bounds keep it safe:

- `MAX_FRONT` (16) — the most options kept per molecule;
- `MAX_LABELS` (200,000) — a ceiling on labels created overall.

Both are honest approximations: with a full front, a genuine option can be
missed. Exact multi-objective shortest paths are NP-hard in general, so some
bound is unavoidable.

On this dataset the cap does not bind, and that was checked rather than
assumed: rebuilding with `MAX_FRONT` raised to 64 produces **identical**
Pareto output for every target. The largest front the dataset actually
needs is aspirin's six routes.

### Reporting

`label_to_plan` turns a target label back into a real plan by following
`parent` links with a stack, then calls `plan_build` so shared intermediates
are paid for once. The reported cost and hazard are the **plan** values, not
the additive search values — the same distinction as in B-Path.

Routes are sorted by cost, so the first is cheapest and the last is
greenest.

### Complexity

Bounded by O(V × P × R × P^k) in the worst case, where P is the front limit
and k the reactants per reaction — exponential in k, which is why k is small
and P is capped. In practice the fronts stay tiny and the run is
indistinguishable from B-Path.

---

## 6.4 The three side by side

| | Dijkstra | B-Path | Pareto |
|---|---|---|---|
| Structure | ordinary graph (pretend) | hypergraph | hypergraph |
| Frontier | binary heap | binary heap | queue (worklist) |
| Per molecule | one cost | one cost | a front of labels |
| AND condition | ignored | counter reaches zero | all fronts non-empty |
| Settles each molecule | once | once | revisited on change |
| Objectives | 1 | 1 | 2 |
| Correct? | no | yes | yes |
| Complexity | O((V+R) log V) | O((V+R) log V) | bounded by the front limit |

### On the same question: aspirin

| Solver | Answer |
|---|---|
| Dijkstra | cost 2.60 — **impossible**, uses the restricted catalyst in R07 |
| B-Path | cost 6.60, hazard 17.70 — executable, 2 steps |
| Pareto | 6 routes, from (6.60, 17.70) to (19.80, 2.40) |

---

Next: [Plans and costs](07-plans-and-costs.md).
