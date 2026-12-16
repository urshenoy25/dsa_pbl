/**
 * @file pareto_solver.h
 * @brief Multi-Objective Pareto-Front B-Path Search (Economic Cost vs. Green Hazard).
 *
 * INNOVATION: Instead of collapsing (cost, hazard) into a single scalar weight,
 * we maintain a Non-Dominated Front F[v] of (cost, hazard, dag) label tuples at
 * each vertex. A label L1=(c1,g1) dominates L2=(c2,g2) iff c1≤c2 AND g1≤g2
 * with at least one strict inequality.
 *
 * During hyperedge firing, we:
 *   1. Enumerate cross-products of Pareto labels from each reactant in T(e).
 *   2. For each combination, compute the combined (cost, hazard) of the new label.
 *   3. Insert into F[h(e)] and prune any newly dominated labels.
 *
 * Result: a full Pareto Front for the target showing the trade-off between
 * cheap routes (high hazard) and green routes (higher cost).
 *
 * Complexity: O(P^k · (V + Σ|T(e)|) · log V) where P = max front size, k = max |T(e)|.
 */
#ifndef PARETO_SOLVER_H
#define PARETO_SOLVER_H

#include "hypergraph.h"

#define MAX_PARETO_LABELS     64   /* Max non-dominated labels per vertex */
#define MAX_PARETO_FRONT      256  /* Max labels in final target Pareto front */
#define MAX_DOMINATED_LABELS  512  /* Max dominated target candidates logged */

typedef struct ParetoLabel {
    double cost;                         /* Economic cost of the synthesis plan */
    double hazard;                       /* Green hazard score */
    int    edge_used;                    /* Hyperedge ID that produced this label */
    int    valid;                        /* 1 if this slot is occupied */
    char   last_rxn[64];                 /* Final reaction name producing this route */
    int    parent_label[MAX_REACTANTS];  /* Reactant label slot indices in fronts[] */
} ParetoLabel;

typedef struct ParetoFront {
    ParetoLabel labels[MAX_PARETO_LABELS];
    int         size;
} ParetoFront;

typedef struct ParetoResult {
    ParetoFront fronts[MAX_VERTICES];  /* Pareto front at each vertex */
    int         unreached_count[MAX_HYPEREDGES];
    int         target;
    int         n_pareto;              /* Number of non-dominated target solutions */

    /* Final Pareto front for the target vertex */
    ParetoLabel target_front[MAX_PARETO_FRONT];
    int         target_front_size;

    /* Dominated candidate labels evaluated at the target vertex */
    ParetoLabel dominated[MAX_DOMINATED_LABELS];
    int         n_dominated;
} ParetoResult;

/**
 * @brief Run the multi-objective Pareto-front B-Path search.
 *
 * Pre-conditions:  hg adjacency lists built; target_id < hg->n_vertices.
 * Post-conditions: result->target_front contains the Pareto-optimal routes.
 *
 * @param hg         The reaction hypergraph.
 * @param target_id  Vertex ID of the target molecule.
 * @param result     Output struct (caller-allocated).
 */
void pareto_solve(const Hypergraph *hg, int target_id, ParetoResult *result);

/**
 * @brief Check if label L1 dominates label L2.
 * @return 1 if L1 dominates L2, 0 otherwise.
 */
int pareto_dominates(const ParetoLabel *L1, const ParetoLabel *L2);

/**
 * @brief Add a label to a ParetoFront, pruning any dominated labels.
 * @return 1 if the label was inserted (non-dominated), 0 if dominated.
 */
int pareto_front_add(ParetoFront *front, const ParetoLabel *label);

/**
 * @brief Print the Pareto front for the target to stdout.
 * Shows each non-dominated (cost, hazard) point labeled as cheap/green/balanced.
 */
void pareto_print_result(const Hypergraph *hg, const ParetoResult *result);

/**
 * @brief Export Pareto front data to CSV for plotting.
 * @param filename  Output CSV path (e.g., "output/<target>_pareto.csv").
 */
void pareto_export_csv(const ParetoResult *result, const char *filename);

/**
 * @brief Export dominated candidate routes evaluated at target to CSV.
 * @param filename  Output CSV path (e.g., "output/<target>_dominated.csv").
 */
void pareto_export_dominated_csv(const ParetoResult *result, const char *filename);

/**
 * @brief Backtrack from target_front[route_idx] and export the full synthesis DAG to DOT.
 *
 * @param hg         The reaction hypergraph.
 * @param res        Solved ParetoResult containing fronts[] and target_front[].
 * @param route_idx  Index in res->target_front (0 <= route_idx < res->target_front_size).
 * @param filename   Output Graphviz .dot path.
 */
void pareto_export_route_dot(const Hypergraph *hg, const ParetoResult *res,
                             int route_idx, const char *filename);

#endif /* PARETO_SOLVER_H */
