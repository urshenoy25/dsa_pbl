/**
 * @file hypergraph.c
 * @brief Directed B-Hypergraph construction, adjacency list building, and DOT export.
 */
#include "hypergraph.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

void hypergraph_init(Hypergraph *hg) {
    memset(hg, 0, sizeof(Hypergraph));
    hg->n_vertices = 0;
    hg->n_edges    = 0;
}

int hypergraph_add_vertex(Hypergraph *hg, const char *smiles,
                          int purchasable, double buy_cost, double buy_hazard) {
    if (hg->n_vertices >= MAX_VERTICES) {
        fprintf(stderr, "[hypergraph] MAX_VERTICES (%d) exceeded\n", MAX_VERTICES);
        return -1;
    }
    int id = hg->n_vertices++;
    Vertex *v = &hg->vertices[id];
    v->id         = id;
    v->purchasable = purchasable;
    v->buy_cost   = buy_cost;
    v->buy_hazard = buy_hazard;
    strncpy(v->smiles, smiles, MAX_SMILES_LEN - 1);
    v->smiles[MAX_SMILES_LEN - 1] = '\0';
    hg->fwd_degree[id] = 0;
    hg->bwd_degree[id] = 0;
    return id;
}

int hypergraph_add_edge(Hypergraph *hg, const int *reactants, int n_reactants,
                        int product, double reaction_cost, double green_hazard,
                        const char *name) {
    if (hg->n_edges >= MAX_HYPEREDGES) {
        fprintf(stderr, "[hypergraph] MAX_HYPEREDGES (%d) exceeded\n", MAX_HYPEREDGES);
        return -1;
    }
    if (n_reactants <= 0 || n_reactants > MAX_REACTANTS) {
        fprintf(stderr, "[hypergraph] Invalid reactant count: %d\n", n_reactants);
        return -1;
    }
    int id = hg->n_edges++;
    Hyperedge *e = &hg->edges[id];
    e->id           = id;
    e->n_reactants  = n_reactants;
    e->product      = product;
    e->reaction_cost = reaction_cost;
    e->green_hazard  = green_hazard;
    strncpy(e->name, name ? name : "rxn", 63);
    e->name[63] = '\0';
    for (int i = 0; i < n_reactants; i++) {
        e->reactants[i] = reactants[i];
        hg->fwd_degree[reactants[i]]++;  /* v is a reactant in this edge */
    }
    hg->bwd_degree[product]++;
    return id;
}

/**
 * @brief Build forward-star and backward-star adjacency lists.
 * Uses prefix-sum (counting sort) to fill sorted adjacency arrays.
 * Complexity: O(V + Σ|T(e)|).
 */
void hypergraph_build_adjacency(Hypergraph *hg) {
    int V = hg->n_vertices;

    /* --- Forward star (molecule → hyperedges where it is a reactant) --- */
    hg->fwd_start[0] = 0;
    for (int v = 0; v < V; v++)
        hg->fwd_start[v + 1] = hg->fwd_start[v] + hg->fwd_degree[v];
    /* Reset degree counters to use as fill pointers */
    int fill[MAX_VERTICES] = {0};
    for (int e = 0; e < hg->n_edges; e++) {
        for (int r = 0; r < hg->edges[e].n_reactants; r++) {
            int v = hg->edges[e].reactants[r];
            int slot = hg->fwd_start[v] + fill[v];
            hg->fwd_adj[slot] = e;
            fill[v]++;
        }
    }

    /* --- Backward star (molecule → hyperedges that produce it) --- */
    hg->bwd_start[0] = 0;
    for (int v = 0; v < V; v++)
        hg->bwd_start[v + 1] = hg->bwd_start[v] + hg->bwd_degree[v];
    int bfill[MAX_VERTICES] = {0};
    for (int e = 0; e < hg->n_edges; e++) {
        int v = hg->edges[e].product;
        int slot = hg->bwd_start[v] + bfill[v];
        hg->bwd_adj[slot] = e;
        bfill[v]++;
    }
}

void hypergraph_print(const Hypergraph *hg) {
    printf("=== Hypergraph: %d vertices, %d hyperedges ===\n",
           hg->n_vertices, hg->n_edges);
    printf("\n--- Molecules ---\n");
    for (int v = 0; v < hg->n_vertices; v++) {
        const Vertex *u = &hg->vertices[v];
        printf("  [%2d] %-30s purchasable=%d buy_cost=%.2f hazard=%.2f\n",
               v, u->smiles, u->purchasable, u->buy_cost, u->buy_hazard);
    }
    printf("\n--- Reactions ---\n");
    for (int e = 0; e < hg->n_edges; e++) {
        const Hyperedge *he = &hg->edges[e];
        printf("  [%2d] %-20s {", e, he->name);
        for (int r = 0; r < he->n_reactants; r++) {
            printf("%s%s", hg->vertices[he->reactants[r]].smiles,
                   r < he->n_reactants - 1 ? ", " : "");
        }
        printf("} --> %s  cost=%.2f hazard=%.2f\n",
               hg->vertices[he->product].smiles,
               he->reaction_cost, he->green_hazard);
    }
}

void hypergraph_export_dot(const Hypergraph *hg, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) { fprintf(stderr, "Cannot open %s\n", filename); return; }

    fprintf(f, "digraph HypergraphNetwork {\n");
    fprintf(f, "  rankdir=LR;\n");
    fprintf(f, "  node [fontname=\"Helvetica\"];\n\n");

    /* Molecule nodes */
    for (int v = 0; v < hg->n_vertices; v++) {
        const Vertex *u = &hg->vertices[v];
        const char *color = u->purchasable ? "lightgreen" : "lightyellow";
        fprintf(f, "  mol_%d [label=\"%s\\n(cost=%.1f)\", shape=ellipse, style=filled, fillcolor=%s];\n",
                v, u->smiles, u->purchasable ? u->buy_cost : 0.0, color);
    }
    fprintf(f, "\n");

    /* Reaction hyperedge nodes + edges */
    for (int e = 0; e < hg->n_edges; e++) {
        const Hyperedge *he = &hg->edges[e];
        fprintf(f, "  rxn_%d [label=\"%s\\ncost=%.1f\\nhazard=%.1f\", shape=box, style=filled, fillcolor=lightblue];\n",
                e, he->name, he->reaction_cost, he->green_hazard);
        for (int r = 0; r < he->n_reactants; r++)
            fprintf(f, "  mol_%d -> rxn_%d;\n", he->reactants[r], e);
        fprintf(f, "  rxn_%d -> mol_%d;\n", e, he->product);
    }

    fprintf(f, "}\n");
    fclose(f);
    printf("[DOT] Hypergraph exported to %s\n", filename);
}
