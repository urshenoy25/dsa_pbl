# 10. Testing

Three layers: hand-built scenarios that each isolate one failure, unit tests
over everything, and a benchmark that measures the claims at scale.

```bash
make test                 # 84 checks
./retrosyn --scenarios    # T1-T5 with full output
./retrosyn --benchmark    # timings and memory
./retrosyn --demo         # all of it
```

---

## 10.1 The five scenarios — `src/scenarios.c`

Each is a miniature network, small enough to work out by hand, that isolates
exactly one way flattening goes wrong. Run with output by
`./retrosyn --scenarios`, and silently as assertions by the test suite.

### T1 — the Dijkstra trap

```
buy A 1.0        buy B 1.5        X cannot be bought or made
R1: A + X -> T  @ 2.0     cheap, but X does not exist
R2: A + B -> T  @ 10.0    expensive, but real
```

Dijkstra reaches T through A along R1 for a claimed 3.00 and never asks
about X. B-Path blocks R1 — its counter never reaches zero — and returns R2
at 12.50.

**Passes when:** Dijkstra's verdict is `impossible`, B-Path's plan costs
12.50.

### T2 — a reversible reaction

```
buy A 1.0
A -> B  @ 2.0
B -> A  @ 1.0        the reverse reaction: a cycle
B -> T  @ 5.0
```

The control case. Both solvers must terminate and agree on 8.00. The
`done[]` array is what stops the `A -> B -> A` cycle being walked forever.

This is also the one scenario where flattening is **harmless**: a straight
chain with one reactant per step and nothing to converge. Having a case
where the baseline is right matters — it shows the other failures come from
the AND condition, not from Dijkstra being broken in general.

**Passes when:** both report 8.00 and Dijkstra's verdict is `executable`.

### T3 — an unreachable target

```
buy A 1.0        buy B 2.0
A + B -> C  @ 3.0
T is never produced by anything
```

**Passes when:** both report the target unreachable. Checks the easy case is
not broken by the AND machinery.

### T4 — a partial AND-node

```
buy A 1.0        U cannot be bought or made
A + U -> T  @ 3.0
```

The only route needs something impossible. Dijkstra still returns a route
(verdict `impossible`); B-Path correctly reports that **no plan exists**.

The difference from T1 is the right answer: in T1 there *is* a valid
alternative and B-Path must find it; here there is none and B-Path must say
so rather than inventing one.

**Passes when:** Dijkstra says `impossible`, B-Path says unreachable.

### T5 — a convergent route

```
buy M 5.0
M -> P1    @ 1.0
M -> P2    @ 1.0
P1 + P2 -> T  @ 2.0
```

Both branches need M. Three separate things are checked:

- tree cost is **14.00** — M counted twice by the search;
- plan cost is **9.00** — M bought once, which is the truth;
- Dijkstra's verdict is **incomplete** and its 8.00 is below the real 9.00.

This is the scenario that exposes the second failure mode. Every reactant
here is obtainable — nothing is impossible — yet Dijkstra's answer is still
unusable, because a path cannot describe two branches joining.

**Passes when:** all three hold.

### Summary

| | Dijkstra | B-Path |
|---|---|---|
| T1 | impossible | 12.50, valid route found |
| T2 | executable, 8.00 | 8.00 |
| T3 | unreachable | unreachable |
| T4 | impossible | no plan exists |
| T5 | incomplete, 8.00 | tree 14.00, plan 9.00 |

---

## 10.2 Unit tests — `tests/test_main.c`

84 checks, one binary, exit code 0 when everything passes. Run from the
project root because the dataset tests read `data/`.

```c
#define CHECK(cond)  /* records a failure with the line number, keeps going */
```

The suite does not stop at the first failure — one broken thing should not
hide the state of everything else.

### What is covered

| Group | Checks |
|---|---|
| vector / stack / queue | growth, LIFO order, FIFO order, **wrap-around** after the circular buffer grows |
| list / heap | head insertion, and that popping a heap yields keys in sorted order |
| hash map | insert, update, miss, 1,000 inserts forcing several rehashes, lookup afterwards |
| BST | case-insensitive in-order traversal, find, miss |
| trie | prefix hit count, no-match, exact lookup, prefix that is not a word |
| union-find | set count after merges, same-set and different-set queries |
| graph | duplicate molecules collapse, lookup by name and SMILES, malformed reaction rejected, adjacency sizes, reachability, family count |
| strbuf | growth past the initial buffer, JSON escaping of `"` and `\` |
| SMILES | valid strings, unclosed bracket, wrongly ordered brackets, unclosed ring, empty, atom count, and name-vs-SMILES discrimination |
| reaction text | labels, `>>` arrow, defaults, `mol` aliases, error counting, cost parsing |
| bracket safety | `[NH4+] + C[C@H](N)C -> Product` parses as **two** reactants |
| round-trip | dataset → text → dataset keeps molecules, reactions, hash keys and the answer |
| dataset | 49 molecules, 34 reactions, the Aspirin trap, convergent costs, Ibuprofen's three Pareto routes, unreachable target, DOT export |
| scenarios | all five, as assertions |

### Two tests worth pointing at

**Bracket safety.** The parser must not split `[NH4+]` on its `+`. This test
would have caught the most likely parsing bug in the project, and it is the
reason `find_outside_brackets` exists.

**Round-trip.** Write the dataset out as text, read it back, and require the
copy to match on molecule count, reaction count, **hash-map key count**, and
the cost of synthesising aspirin. The key count is the sharp one: it fails
if SMILES are lost, which is exactly the bug the `mol` line was added to
fix. It was found by noticing the network summary showed 48 molecules and
48 keys instead of 49 and 98.

### Real bugs these caught

- Bracket atoms like `[NH4+]` counted as zero atoms, so valid SMILES were
  rejected.
- The text round-trip silently dropped every SMILES string, so a SMILES
  target stopped resolving after a network had been written out and
  reloaded.
- `buy X 1.8` with one number set the *hazard* instead of the cost.
- Chemical names such as `1-(4-Isobutylphenyl)ethanol` were mistaken for
  broken SMILES and produced a wall of spurious warnings.

---

## 10.3 The benchmark — `src/benchmark.c`

Random networks at four sizes, 30 target queries each.

### The networks

Molecules are numbered so that reactions always run from lower to higher
ids, which guarantees the network is acyclic and that most targets are
makeable:

- the first fifth are **purchasable**;
- the next 2% are **dead ends** — never produced by anything;
- the rest are **intermediates**, each with one to three competing routes
  drawn from lower-numbered molecules.

Reactions involving a dead end are given a **low cost**, deliberately, to
tempt the baseline into picking them. That is how the trap rate is
generated rather than assumed.

### Reproducibility

`rand()` differs between platforms and C libraries, so the same seed would
produce different networks on Windows and Linux and the numbers could not be
compared. The benchmark uses its own **xorshift32** generator — eight lines,
identical everywhere:

```c
rng_state ^= rng_state << 13;
rng_state ^= rng_state >> 17;
rng_state ^= rng_state << 5;
```

### Results

| Molecules | Reactions | Dijkstra ms | B-Path ms | impossible | incomplete | adj. lists | matrix |
|---|---|---|---|---|---|---|---|
| 1,000 | 1,569 | 0.220 | 0.128 | 40.0% | 50.0% | 117 KB | 1.5 MB |
| 5,000 | 7,769 | 0.830 | 0.489 | 40.0% | 53.3% | 582 KB | 37 MB |
| 20,000 | 31,117 | 7.012 | 4.177 | 43.3% | 50.0% | 2.3 MB | 594 MB |
| 50,000 | 77,899 | 30.668 | 20.493 | 43.3% | 56.7% | 5.7 MB | 3.6 GB |

### Reading them

**Correctness.** The two bad verdicts total **90–100%** of everything
Dijkstra returns. At 50,000 molecules the split is 43.3 + 56.7 = 100%: not
one usable route. B-Path produces neither kind, at any size.

**Speed.** B-Path is *faster*, by roughly a third, despite being the correct
algorithm. The AND gate rejects reactions before they are relaxed, so it
does less work. The headline is that correctness here costs nothing — both
are O((V + R) log V).

Dijkstra's time includes `judge_route`, which is fair: without checking, its
answer cannot be trusted at all.

**Memory.** The matrix column is what the incidence-matrix representation
would need. It grows as the product of molecules and reactions and reaches
3.6 GB while the adjacency lists are still under 6 MB. Reaction networks are
sparse, and the structure should match.

### Scaling

From 1,000 to 50,000 molecules — 50× — B-Path's time goes from 0.128 ms to
20.493 ms, about 160×. Slightly worse than the 50 × log(50,000)/log(1,000) ≈
78 the complexity suggests, which is expected: cache behaviour degrades as
the arrays outgrow the processor's caches, and reactions per molecule rises
slightly with size.

---

## 10.4 Memory and undefined behaviour

The development machine had neither Valgrind nor the sanitizer runtimes
installed, so the full demo was checked with:

- **UBSan in trap mode** (`-fsanitize=undefined,bounds-strict
  -fsanitize-trap=all`), which needs no runtime library and aborts on
  undefined behaviour;
- **glibc heap checking** (`MALLOC_CHECK_=3`, `MALLOC_PERTURB_=165`), which
  detects double frees, overflows and reads of freed memory;
- **`gcc -fanalyzer`**, static analysis for leaks and null dereferences.

All clean. Every structure has a matching `*_free`, and the solvers free
their scratch arrays before returning.

If you have Valgrind, this is still the better check:

```bash
valgrind --leak-check=full ./retrosyn --demo
```

---

Next: [Function reference](11-function-reference.md).
