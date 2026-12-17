# 7. Plans and costs

The search produces a *cost*. Turning that into a *plan a chemist can run*
is a separate step, and the two disagree about the price. This page explains
why, because it is one of the more interesting results in the project.

## Tree cost vs. plan cost

The B-Path search computes, for every molecule:

```
cost[product] = reaction cost + sum of the costs of all reactants
```

That recursion is a **tree**: each reactant contributes its own whole
sub-cost. But a real synthesis is a **DAG** — if two branches both need the
same intermediate, you make one batch and split it. You pay once.

So the search's number, `tree_cost`, counts a shared intermediate once per
*use*. The real number, `plan.cost`, counts it once per *existence*.

### Scenario T5, the smallest possible example

```
M (buy, 5.00)
  ├── M -> P1   (1.00)
  └── M -> P2   (1.00)
        P1 + P2 -> T   (2.00)
```

**Tree cost**, as the search computes it:

```
cost[M]  = 5.00
cost[P1] = 1.00 + cost[M] = 6.00
cost[P2] = 1.00 + cost[M] = 6.00
cost[T]  = 2.00 + cost[P1] + cost[P2] = 14.00     <- M paid for twice
```

**Plan cost**, what you actually spend:

```
buy M once        5.00
run M -> P1       1.00
run M -> P2       1.00
run P1 + P2 -> T  2.00
                 -----
                  9.00
```

The program prints both:

```
Plan cost : 9.00  (tree cost 14.00; shared intermediates paid once)
```

On the real dataset, `Convergent_Heterocycle_API` shares an acetylacetone
intermediate between two branches: tree cost **36.20**, plan cost **24.30**
— a third of the apparent price is double-counting.

### Does the double-counting break the search?

It can bias it. Because the search compares tree costs, it could prefer a
route whose tree cost is lower but whose plan cost is higher, if the other
route shares more. Computing true DAG costs during the search would mean
tracking, for every partial solution, the *set* of intermediates already
paid for — which turns a shortest-path problem into a set-cover-like one,
and that is NP-hard.

So the design is: **search on tree cost, report plan cost.** The search
stays O((V + R) log V), the reported number is the true one, and both are
printed so the gap is visible rather than hidden. For a convergent synthesis
the plan cost is always ≤ the tree cost, so the reported figure is never an
overstatement.

This is a genuine approximation and is called out rather than glossed over.

## Building the plan — `plan_build`

Input: `made_by[m]`, the reaction chosen for each molecule (`-1` = bought).
Output: the reactions in runnable order, plus the true cost and hazard.

Two requirements:

1. **Each molecule counted once**, however many branches need it.
2. **Post-order**: a reaction appears only after the reactions that make
   its reactants, so the list can be followed top to bottom.

### One stack, two phases

Recursion would give post-order naturally but risks overflowing the call
stack on a deep network. An explicit stack is used instead, with a sign
trick to encode the two phases of a visit:

- a value `m >= 0` means **"expand m"**;
- the value `-(m + 1)` means **"m's reactants are done, now emit m"**.

```c
stack_push(&st, target);
while (!stack_empty(&st)) {
    int x = stack_pop(&st);

    if (x < 0) {                    /* phase 2: emit */
        int m = -x - 1;
        int r = made_by[m];
        if (r >= 0) {
            vec_push(&p->steps, r);
            p->cost   += g->rxns[r].cost;
            p->hazard += g->rxns[r].hazard;
        } else {
            p->cost   += g->mols[m].cost;     /* a purchase */
            p->hazard += g->mols[m].hazard;
        }
        continue;
    }

    if (seen[x]) continue;          /* shared intermediate: only once */
    seen[x] = 1;
    stack_push(&st, -(x + 1));      /* emit after the reactants */

    int r = made_by[x];
    if (r < 0) continue;            /* bought: nothing to expand */
    for (each reactant of r)
        if (!seen[reactant]) stack_push(&st, reactant);
}
```

The `seen[]` array does double duty: it prevents infinite recursion on
cycles *and* it is exactly what makes a shared intermediate contribute once.
The `-(m+1)` encoding works because molecule ids are non-negative, so the
sign is a free extra bit.

### Reading the output

```
Step 1. R30 Claisen_Acetylacetone: Acetone + Ethyl_Acetate -> Acetylacetone_Shared
Step 2. R32 Isoxazole_Cyclization: Acetylacetone_Shared + Hydroxylamine -> BranchB
Step 3. R31 Pyrimidinone_Cyclization: Acetylacetone_Shared + Ammonia -> BranchA
Step 4. R33 Convergent_Heterocycle_Coupling: BranchA + BranchB -> API
```

The shared intermediate is made once in step 1 and used by steps 2 and 3 —
the convergent shape that a path cannot express, and the reason step 4 can
exist at all.

## Hazard

Hazard is accumulated exactly like cost: each reaction's hazard plus each
purchase's hazard, counted once per plan. It is a crude model — real green
chemistry weighs solvent, waste and energy separately — but it is enough to
create a genuine trade-off against cost, which is the point.

## Graphviz export — `export_dot`

`export_dot` writes any set of reactions as a graph. Molecules are ellipses,
reactions are boxes, so a hyperedge is drawn correctly as several arrows
into one box and one arrow out:

```
Phenol ──┐
         ├──> [ R01 Kolbe ] ──> Salicylic_Acid
CO2   ───┘
```

Colours: green = purchasable, yellow = intermediate, gold = the target,
**salmon = cannot be made**, with the arrow into the reaction drawn as a red
dashed line labelled "missing". That is what makes the Dijkstra trap visible
at a glance in `output/T1_dijkstra.dot`.

Text in labels goes through `dot_text`, which escapes `"` and `\` — without
it, a SMILES containing a backslash (a legitimate bond symbol) would produce
a file Graphviz refuses to read.

Render with:

```bash
dot -Tpng output/Aspirin_bpath.dot -o aspirin.png
```

or run `python3 viz/plot_results.py` to convert everything in `output/` at
once.

---

Next: [File formats](08-formats.md).
