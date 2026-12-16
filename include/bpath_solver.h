/**
 * @file bpath_solver.h
 * @brief B-Path Shortest Hyperpath Search with convergent DAG deduplication and cycle guards.
 *
 * ALGORITHM OVERVIEW:
 *   1. unreached_count[e] = |T(e)| for every hyperedge e.
 *   2. Insert all purchasable molecules s ∈ S into the Min-Heap at cost c_buy(s).
 *   3. While heap is non-empty:
 *       a. Extract molecule u with minimum DAG cost.
 *       b. If visited[u], skip (cycle guard for A ↔ B reversible reactions).
 *       c. Mark visited[u] = true.
 *       d. For each outgoing hyperedge e where u ∈ T(e):
 *            Decrement unreached_count[e].
 *            If unreached_count[e] == 0  (AND-node gate: ALL reactants reachable):
 *              Compute convergent DAG cost:
 *                C_DAG = reaction_cost(e) + Σ_{r ∈ T(e)} C_DAG(r)
 *                       − shared_intermediate_savings  (deduplicated)
 *              If better than best_cost[h(e)]: push/decrease-key h(e).
 *   4. Reconstruct synthesis DAG from stored predecessor hyperedges.
 *
 * Key guarantee: a hyperedge fires ONLY when ALL its reactants are finalized,
 * enforcing the AND-node (multi-predecessor) semantics of chemical reactions.
 *
 * Complexity: O((V + Σ|T(e)|) log V)  — same asymptotic as Dijkstra but correct.
 */
#ifndef BPATH_SOLVER_H
#define BPATH_SOLVER_H

#include "hypergraph.h"
#include "min_heap.h"

#define BPATH_INF  1e18
#define MAX_DAG_EDGES  8192 /* Max edges in a reconstructed synthesis DAG */

typedef struct BPathResult {
    double best_cost[MAX_VERTICES];    /* Additive tree cost to each vertex */
    double dag_cost;                   /* True convergent DAG cost (unique leaves & edges) */
    int    best_edge[MAX_VERTICES];    /* Which hyperedge was used to reach vertex */
    int    visited[MAX_VERTICES];
    int    unreached_count[MAX_HYPEREDGES];  /* Remaining unreached reactants */
    int    target;
    int    reachable;                  /* 1 if target was proven reachable */

    /* Synthesis DAG: list of hyperedge IDs forming the optimal plan */
    int    dag_edges[MAX_DAG_EDGES];
    int    dag_size;
} BPathResult;

/**
 * @brief Run the B-Path shortest hyperpath search.
 *
 * Pre-conditions:  hg adjacency lists built; target_id < hg->n_vertices.
 * Post-conditions: result->reachable set; result->dag_edges holds optimal plan.
 * Complexity:      O((V + Σ|T(e)|) log V).
 *
 * @param hg         The reaction hypergraph.
 * @param target_id  Vertex ID of the desired product.
 * @param result     Output struct (caller-allocated).
 */
void bpath_solve(const Hypergraph *hg, int target_id, BPathResult *result);

/**
 * @brief Reconstruct the synthesis DAG (set of hyperedge IDs) for the target.
 * Performs DFS from target following best_edge[] pointers.
 * Deduplicates shared intermediates so each intermediate appears exactly once.
 *
 * @param result  The solver result (must have reachable == 1).
 * @param hg      The hypergraph.
 */
void bpath_reconstruct_dag(BPathResult *result, const Hypergraph *hg);

/**
 * @brief Print the synthesis DAG to stdout.
 */
void bpath_print_result(const Hypergraph *hg, const BPathResult *result);

/**
 * @brief Export the optimal synthesis DAG to a Graphviz .dot file.
 * AND-nodes (reactions) shown as boxes; molecules as ellipses.
 */
void bpath_export_dot(const Hypergraph *hg, const BPathResult *result,
                      const char *filename);

#endif /* BPATH_SOLVER_H */
