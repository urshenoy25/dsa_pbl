/**
 * @file hypergraph.h
 * @brief Directed B-Hypergraph with Forward-Star and Backward-Star adjacency lists.
 *
 * Each vertex V is a chemical species (molecule).
 * Each hyperedge E = (T(e), h(e)) represents a reaction:
 *   T(e) ⊆ V  — set of reactants (AND-node: ALL must be reachable)
 *   h(e) ∈ V  — unique product
 *
 * Forward star:  molecule → list of hyperedges where it appears as a reactant.
 *                Used during B-Path search to trigger AND-node counters.
 * Backward star: molecule → list of hyperedges that produce it.
 *                Used for path reconstruction.
 *
 * Space: O(V + Σ|T(e)|)  — sparse representation avoids O(V·E) incidence matrix.
 */
#ifndef HYPERGRAPH_H
#define HYPERGRAPH_H

#include <stddef.h>

#define MAX_SMILES_LEN    256
#define MAX_REACTANTS     16    /* Max reactants per hyperedge */
#define MAX_VERTICES      8192
#define MAX_HYPEREDGES    16384
#define MAX_ADJ           65536 /* Total adjacency list slots */

/* ── Vertex (Molecule) ─────────────────────────────────────────────────────── */
typedef struct Vertex {
    int    id;
    char   smiles[MAX_SMILES_LEN];
    int    purchasable;   /* 1 if commercially available starting material */
    double buy_cost;      /* Economic cost to purchase (if purchasable) */
    double buy_hazard;    /* Green hazard score of the raw material */
} Vertex;

/* ── Hyperedge (Reaction) ───────────────────────────────────────────────────── */
typedef struct Hyperedge {
    int    id;
    int    reactants[MAX_REACTANTS]; /* Vertex IDs of T(e) */
    int    n_reactants;              /* |T(e)| */
    int    product;                  /* Vertex ID of h(e) */
    double reaction_cost;            /* Economic: reagent cost + operational cost */
    double green_hazard;             /* Solvent toxicity + E-factor tier */
    char   name[64];                 /* Human-readable reaction name */
} Hyperedge;

/* ── Main Hypergraph struct ─────────────────────────────────────────────────── */
typedef struct Hypergraph {
    Vertex     vertices[MAX_VERTICES];
    Hyperedge  edges[MAX_HYPEREDGES];
    int        n_vertices;
    int        n_edges;

    /*
     * Forward star: fwd_adj[v] = array of hyperedge IDs where v ∈ T(e).
     * fwd_start[v]..fwd_start[v+1]-1 indexes into fwd_adj[].
     * Built by hypergraph_build_adjacency() after all vertices/edges are added.
     */
    int fwd_adj[MAX_ADJ];
    int fwd_start[MAX_VERTICES + 1];

    /*
     * Backward star: bwd_adj[v] = array of hyperedge IDs where h(e) == v.
     */
    int bwd_adj[MAX_ADJ];
    int bwd_start[MAX_VERTICES + 1];

    /* Scratch counts for building adjacency lists */
    int fwd_degree[MAX_VERTICES];
    int bwd_degree[MAX_VERTICES];
} Hypergraph;

/**
 * @brief Initialize a hypergraph to empty state.
 */
void hypergraph_init(Hypergraph *hg);

/**
 * @brief Add a vertex (molecule).
 * @return Assigned vertex ID, or -1 on failure.
 */
int hypergraph_add_vertex(Hypergraph *hg, const char *smiles,
                          int purchasable, double buy_cost, double buy_hazard);

/**
 * @brief Add a hyperedge (reaction).
 * @param reactants    Array of reactant vertex IDs.
 * @param n_reactants  Number of reactants.
 * @param product      Product vertex ID.
 * @return Assigned hyperedge ID, or -1 on failure.
 */
int hypergraph_add_edge(Hypergraph *hg, const int *reactants, int n_reactants,
                        int product, double reaction_cost, double green_hazard,
                        const char *name);

/**
 * @brief Build forward-star and backward-star adjacency lists.
 * Must be called after all vertices and edges are added, before any solver runs.
 * Complexity: O(V + Σ|T(e)|).
 */
void hypergraph_build_adjacency(Hypergraph *hg);

/**
 * @brief Print a summary of the hypergraph to stdout.
 */
void hypergraph_print(const Hypergraph *hg);

/**
 * @brief Export the hypergraph structure to a Graphviz .dot file.
 * @param filename  Output path (e.g., "output/network.dot").
 */
void hypergraph_export_dot(const Hypergraph *hg, const char *filename);

#endif /* HYPERGRAPH_H */
