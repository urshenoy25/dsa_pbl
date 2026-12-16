# Retrosynthesis Pathway Optimizer

**Course:** Data Structures and Applications Lab (Part B)  
**Domain:** Computational Chemistry — Directed Hypergraphs & Combinatorial Optimization  

---

## Project Overview

This project implements and benchmarks two chemical synthesis planning (retrosynthesis) engines over the same curated reaction network, exposing a fundamental flaw in classical graph-based approaches:

| Engine | Algorithm | Correctness | Complexity |
|--------|-----------|-------------|------------|
| **Baseline** | Flattened Dijkstra | ❌ May return unexecutable routes | O((V + Σ\|T(e)\|) log V) |
| **Proposed** | B-Path Hyperpath Search | ✅ Enforces AND-node constraints | O((V + Σ\|T(e)\|) log V) |
| **Innovation** | Pareto-Front B-Path | ✅ Full Cost vs. Hazard trade-off | O(P^k · above) |

---

## Project Structure

```
retrosynthesis-optimizer/
├── Makefile                          # Build, test, demo, viz targets
├── README.md
├── data/
│   ├── benchmark_network.json        # Aspirin/Paracetamol/Ibuprofen network
│   ├── test_dijkstra_trap.csv        # T1 scenario data
│   └── test_boundary_cases.csv       # T2–T5 boundary case specs
├── include/                          # Header files (Phase 1–4)
│   ├── hash_map.h                    # FNV-1a open-addressing hash map
│   ├── min_heap.h                    # Indexed binary min-heap (decrease-key)
│   ├── hypergraph.h                  # Directed B-Hypergraph (Forward/Backward Star)
│   ├── dijkstra_flat.h               # Baseline Dijkstra + co-reactant validator
│   ├── bpath_solver.h                # B-Path AND-node solver + convergent DAG
│   └── pareto_solver.h               # Multi-objective Pareto-front solver
├── src/                              # Implementation files
│   ├── hash_map.c
│   ├── min_heap.c
│   ├── hypergraph.c
│   ├── dijkstra_flat.c
│   ├── bpath_solver.c
│   ├── pareto_solver.c
│   └── main.c                        # CLI menu + 5 test scenarios + benchmark
├── tests/
│   └── run_tests.c                   # Automated unit & boundary-case test suite
├── viz/
│   └── plot_results.py               # Graphviz + Matplotlib visualization
└── output/                           # Generated DOT, PNG, CSV files (auto-created)
```

---

## Phase-by-Phase Deliverables

### Phase 1 — Foundations & Core Data Structures
| File | Deliverable |
|------|-------------|
| `include/hash_map.h` + `src/hash_map.c` | FNV-1a hash map, O(1) avg SMILES→ID lookup |
| `include/min_heap.h` + `src/min_heap.c` | Indexed min-heap with O(log V) decrease-key |
| `include/hypergraph.h` + `src/hypergraph.c` | Directed B-Hypergraph, forward/backward star |
| `data/benchmark_network.json` | 50-reaction pharmaceutical network |

### Phase 2 — Baseline vs. B-Path Engine
| File | Deliverable |
|------|-------------|
| `src/dijkstra_flat.c` | Flattened Dijkstra + post-hoc validity checker |
| `src/bpath_solver.c` | B-Path solver: AND-node gate + convergent DAG cost |
| `src/main.c` → T1 | Live demonstration of the Dijkstra trap |

### Phase 3 — Boundary Cases & Robustness
| File | Deliverable |
|------|-------------|
| `tests/run_tests.c` | 25+ automated unit + scenario tests |
| `data/test_boundary_cases.csv` | T2–T5 machine-readable specs |
| DOT export (`.dot` → `.png`) | Visual synthesis DAG comparison |

### Phase 4 — Innovation: Pareto Green Optimization
| File | Deliverable |
|------|-------------|
| `src/pareto_solver.c` | Non-dominated Pareto-front B-Path |
| `data/benchmark_network.json` | Aspirin 3-route Pareto dataset |
| `viz/plot_results.py` | Pareto scatter plot + DOT renders |

### Phase 5 — Visualization & Demo
| Command | Action |
|---------|--------|
| `make demo` | Run all 5 test scenarios end-to-end |
| `make dot` | Render all `.dot` → PNG via Graphviz |
| `python3 viz/plot_results.py` | Full visualization suite |

---

## Quick Start

```bash
# 1. Build
cd retrosynthesis-optimizer
make

# 2. Run the full live demo (all 5 scenarios + benchmark)
./retrosyn --demo

# 3. Run unit tests
make test

# 4. Generate all visualizations
make dot
python3 viz/plot_results.py

# 5. Memory-safe build (AddressSanitizer)
make asan
./retrosyn_asan --demo
```

---

## Key Algorithms

### Flattened Dijkstra (Baseline — INCORRECT)
```
Flatten: (T(e), h(e)) → k independent edges (ui → h(e))
Run standard Dijkstra from purchasable set S
Post-check: flag routes with missing co-reactants
```
**Problem:** Picks a reaction via any single reactant path, ignoring that all co-reactants must be synthesized.

### B-Path Hyperpath Solver (Proposed — CORRECT)
```
unreached_count[e] = |T(e)|  for all e
Seed heap with purchasable molecules
While heap not empty:
    u = extract_min
    if visited[u]: skip  ← CYCLE GUARD (handles A↔B)
    visited[u] = true
    For each e where u ∈ T(e):
        unreached_count[e]--
        If unreached_count[e] == 0:  ← AND-NODE GATE
            cost = reaction_cost(e) + Σ best_cost[r ∈ T(e)]
            Update best_cost[h(e)] if improved
```

### Pareto-Front Extension
```
Replace best_cost[v] with Non-Dominated Front F[v]
On hyperedge firing: enumerate cross-products of Pareto labels
Prune dominated (cost, hazard) pairs after each update
Result: full Pareto front showing cheap↔green trade-off
```

---

## Five Core Test Scenarios

| ID | Scenario | Dijkstra | B-Path |
|----|----------|----------|--------|
| **T1** | Dijkstra Trap | ❌ INVALID (picks route with missing X) | ✅ Rejects R1, picks valid R2 |
| **T2** | Reversible A↔B | Terminates ✓ | Terminates ✓ (cycle guard) |
| **T3** | Unreachable Target | Reports ∞ ✓ | Reports "unreachable" ✓ |
| **T4** | Partial AND-Node | ❌ Invalid (U missing) | ✅ Blocked (count stays 1) |
| **T5** | Convergent Route | Cannot model convergence | ✅ M charged once (cost=9) |

---

## Data Structures — Complexity Justification

| Component | Structure | Complexity | Why Not Naive? |
|-----------|-----------|------------|----------------|
| Molecule Registry | Hash Map (FNV-1a, open-addressing) | O(1) avg lookup | BST: O(log N); linear scan: O(N) |
| Reaction Network | Forward/Backward Star | O(V + Σ\|T(e)\|) space | Incidence matrix: O(V·E) space |
| Search Frontier | Indexed Binary Min-Heap | O(log V) extract + decrease-key | Sorted array: O(V) decrease |
| Reachability | unreached_count[] array | O(1) decrement | No alternative needed |
| Cycle Guard | visited[] boolean array | O(1) check | Hash set overkill for dense V |
| Convergent Cost | DAG edge set (bitset/hash set) | O(\|E_sub\|) union | Tree recursion double-counts |
| Green Trade-off | Pareto-label list per vertex | O(P) dominance check | Scalar collapse hides trade-off |

---

## References

1. Corey & Wipke (1969). Computer-Assisted Design of Complex Organic Syntheses. *Science.*
2. Segler et al. (2018). Planning chemical syntheses with deep neural networks. *Nature.*
3. Fagerberg et al. (2018). Finding the K best synthesis plans. *J. Cheminformatics.*
4. Chen et al. (2020). Retro*: Neural A* Retrosynthetic Planning. *ICML.*
5. Krieger & Kececioglu (2023). Shortest Hyperpaths for Reaction Pathway Inference. *RECOMB.*
6. Ravasco et al. (2024). Integrating Green Chemistry Metrics into CASP.
