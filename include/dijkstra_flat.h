/**
 * @file dijkstra_flat.h
 * @brief Baseline: Flattened-graph Dijkstra over a directed hypergraph.
 *
 * FLATTENING: Each hyperedge e = ({u1,u2,...,uk}, v) is split into k independent
 * directed edges (ui → v), each with weight reaction_cost(e). This discards the
 * AND-node constraint and may produce CHEMICALLY INVALID routes whose co-reactants
 * are never actually synthesized.
 *
 * A post-validation checker detects and flags these invalid routes by verifying
 * that every reactant in every reaction step along the returned path is itself
 * reachable from the purchasable set S.
 *
 * Complexity: O((V + E_flat) log V) where E_flat = Σ|T(e)|.
 */
#ifndef DIJKSTRA_FLAT_H
#define DIJKSTRA_FLAT_H

#include "hypergraph.h"
#include "min_heap.h"

#define DIJKSTRA_INF  1e18

typedef struct DijkstraResult {
    double best_cost[MAX_VERTICES]; /* Shortest distance from S to each vertex */
    int    predecessor[MAX_VERTICES]; /* Predecessor vertex in flat graph */
    int    pred_edge[MAX_VERTICES];   /* Hyperedge ID used (for validation) */
    int    visited[MAX_VERTICES];
    int    target;                  /* Target vertex ID */
    int    reachable;               /* 1 if target was reached */
    int    valid;                   /* 1 if the route passes co-reactant check */
} DijkstraResult;

/**
 * @brief Run flattened Dijkstra on the hypergraph to reach target_id.
 *
 * Pre-conditions:  hg adjacency lists built; target_id < hg->n_vertices.
 * Post-conditions: result->reachable set; result->valid reflects co-reactant check.
 * Complexity:      O((V + Σ|T(e)|) log V).
 *
 * @param hg         The reaction hypergraph.
 * @param target_id  Vertex ID of the desired product.
 * @param result     Output struct (caller-allocated).
 */
void dijkstra_flat_solve(const Hypergraph *hg, int target_id, DijkstraResult *result);

/**
 * @brief Post-hoc co-reactant validity check on the Dijkstra result.
 *
 * Traverses the predecessor chain and verifies every co-reactant of each
 * chosen reaction hyperedge is marked as visited (reachable from S).
 *
 * @return 1 if valid, 0 if any co-reactant is missing (CHEMICALLY INVALID).
 */
int dijkstra_validate_route(const Hypergraph *hg, const DijkstraResult *result);

/**
 * @brief Print the Dijkstra synthesis path to stdout.
 */
void dijkstra_print_result(const Hypergraph *hg, const DijkstraResult *result);

/**
 * @brief Export the Dijkstra result path to a .dot file.
 * Invalid edges (missing co-reactants) are highlighted in red.
 */
void dijkstra_export_dot(const Hypergraph *hg, const DijkstraResult *result,
                         const char *filename);

#endif /* DIJKSTRA_FLAT_H */
