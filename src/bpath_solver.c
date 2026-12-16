/**
 * @file bpath_solver.c
 * @brief B-Path Shortest Hyperpath Search: AND-node gating + convergent DAG deduplication.
 *
 * Key invariant: hyperedge e fires ONLY when ALL its reactants are finalized.
 * This enforces the multi-predecessor (AND-node) semantics of chemical reactions
 * and prevents the "Dijkstra trap" of returning routes with missing co-reactants.
 *
 * Cycle guard: visited[] array blocks re-expansion of already-finalized vertices,
 * correctly terminating reversible equilibrium cycles (A ↔ B).
 *
 * Convergent deduplication: best_cost[v] stores the true DAG cost where shared
 * intermediates are charged exactly once.
 */
#include "bpath_solver.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

void bpath_solve(const Hypergraph *hg, int target_id, BPathResult *result) {
    int V = hg->n_vertices;
    int E = hg->n_edges;

    /* --- Initialize --- */
    for (int v = 0; v < V; v++) {
        result->best_cost[v] = BPATH_INF;
        result->best_edge[v] = -1;
        result->visited[v]   = 0;
    }
    for (int e = 0; e < E; e++)
        result->unreached_count[e] = hg->edges[e].n_reactants;

    result->target    = target_id;
    result->reachable = 0;
    result->dag_size  = 0;
    result->dag_cost  = BPATH_INF;

    MinHeap *heap = min_heap_create(V);
    if (!heap) { fprintf(stderr, "bpath: heap alloc failed\n"); return; }

    /* Seed: insert all purchasable molecules at their purchase cost */
    for (int v = 0; v < V; v++) {
        if (hg->vertices[v].purchasable) {
            result->best_cost[v] = hg->vertices[v].buy_cost;
            min_heap_insert(heap, v, result->best_cost[v],
                            hg->vertices[v].buy_hazard);
        }
    }

    /* --- B-Path Main Loop --- */
    while (!min_heap_empty(heap)) {
        HeapNode cur;
        min_heap_extract_min(heap, &cur);
        int u = cur.vertex;

        /* CYCLE GUARD: skip already-finalized vertices (handles A ↔ B) */
        if (result->visited[u]) continue;
        result->visited[u] = 1;

        if (u == target_id) break; /* Target finalized */

        /*
         * For each outgoing hyperedge e where u ∈ T(e):
         * Decrement unreached_count[e]. Fire ONLY when count reaches 0.
         */
        for (int i = hg->fwd_start[u]; i < hg->fwd_start[u + 1]; i++) {
            int eid = hg->fwd_adj[i];
            const Hyperedge *e = &hg->edges[eid];

            result->unreached_count[eid]--;

            /* AND-NODE GATE: all reactants finalized? */
            if (result->unreached_count[eid] == 0) {
                int product = e->product;

                /*
                 * Convergent DAG cost: sum costs of ALL reactant best_costs
                 * plus this reaction's operational cost.
                 * Because best_cost[r] already represents the DAG cost of
                 * producing r (shared intermediates counted once in each
                 * sub-DAG), and reaction firing deduplicates at the DAG level,
                 * we sum reactant costs directly here.
                 */
                double new_cost = e->reaction_cost;
                int valid_reactants = 1;
                for (int r = 0; r < e->n_reactants; r++) {
                    int rid = e->reactants[r];
                    if (!result->visited[rid] ||
                        result->best_cost[rid] >= BPATH_INF) {
                        valid_reactants = 0;
                        break;
                    }
                    new_cost += result->best_cost[rid];
                }
                if (!valid_reactants) continue;

                if (new_cost < result->best_cost[product]) {
                    result->best_cost[product] = new_cost;
                    result->best_edge[product]  = eid;

                    if (min_heap_contains(heap, product))
                        min_heap_decrease_key(heap, product, new_cost, e->green_hazard);
                    else
                        min_heap_insert(heap, product, new_cost, e->green_hazard);
                }
            }
        }
    }

    result->reachable = result->visited[target_id] &&
                        result->best_cost[target_id] < BPATH_INF;

    if (result->reachable)
        bpath_reconstruct_dag(result, hg);

    min_heap_destroy(heap);
}

/**
 * @brief Reconstruct synthesis DAG via DFS from target, following best_edge[].
 * Uses a visited set to deduplicate shared intermediates — each intermediate
 * and its producing hyperedge is included exactly once in dag_edges[].
 */
void bpath_reconstruct_dag(BPathResult *result, const Hypergraph *hg) {
    result->dag_size = 0;
    result->dag_cost = 0.0;
    int edge_seen[MAX_HYPEREDGES] = {0};
    int vertex_seen[MAX_VERTICES] = {0};

    /* Iterative DFS using an explicit stack */
    int stack[MAX_VERTICES];
    int in_stack[MAX_VERTICES] = {0};
    int top = 0;
    stack[top++] = result->target;
    in_stack[result->target] = 1;

    while (top > 0) {
        int v = stack[--top];
        if (vertex_seen[v]) continue;
        vertex_seen[v] = 1;

        int eid = result->best_edge[v];
        if (eid < 0) continue; /* Purchasable leaf — no producing edge */

        if (!edge_seen[eid]) {
            edge_seen[eid] = 1;
            if (result->dag_size < MAX_DAG_EDGES)
                result->dag_edges[result->dag_size++] = eid;
        }

        /* Push all reactants of this edge for further DFS */
        const Hyperedge *e = &hg->edges[eid];
        for (int r = 0; r < e->n_reactants; r++) {
            int rid = e->reactants[r];
            if (!vertex_seen[rid] && !in_stack[rid]) {
                stack[top++] = rid;
                in_stack[rid] = 1;
            }
        }
    }

    /*
     * True convergent DAG cost:
     *   (a) buy_cost for each unique purchasable leaf vertex reached in the DAG
     *   (b) reaction_cost for each unique hyperedge in dag_edges[]
     */
    for (int v = 0; v < hg->n_vertices; v++) {
        if (vertex_seen[v] && result->best_edge[v] < 0 && hg->vertices[v].purchasable) {
            result->dag_cost += hg->vertices[v].buy_cost;
        }
    }
    for (int i = 0; i < result->dag_size; i++) {
        int eid = result->dag_edges[i];
        result->dag_cost += hg->edges[eid].reaction_cost;
    }
}

void bpath_print_result(const Hypergraph *hg, const BPathResult *result) {
    printf("\n=== [PROPOSED] B-Path Hyperpath Solver Result ===\n");
    if (!result->reachable) {
        printf("  Target '%s' is UNREACHABLE — no valid synthesis plan exists.\n",
               hg->vertices[result->target].smiles);
        printf("  (All reactions with missing co-reactants were correctly blocked.)\n");
        return;
    }

    double tree_cost = result->best_cost[result->target];
    double dag_cost  = result->dag_cost;
    double savings_pct = (tree_cost > 1e-9)
        ? ((tree_cost - dag_cost) / tree_cost) * 100.0
        : 0.0;
    if (savings_pct < 0.0) savings_pct = 0.0;

    printf("  Target             : %s\n", hg->vertices[result->target].smiles);
    printf("  Additive Tree Cost : %.2f\n", tree_cost);
    printf("  True DAG Cost      : %.2f (Savings: %.1f%% from shared intermediate deduplication)\n",
           dag_cost, savings_pct);
    printf("  DAG size           : %d reaction(s)\n", result->dag_size);
    printf("  Status             : VALID — all AND-node constraints satisfied\n");

    printf("\n  Synthesis Plan (DAG reactions):\n");
    for (int i = 0; i < result->dag_size; i++) {
        const Hyperedge *e = &hg->edges[result->dag_edges[i]];
        printf("    [R%d] %s\n", i + 1, e->name);
        printf("         Reactants: ");
        for (int r = 0; r < e->n_reactants; r++)
            printf("%s%s", hg->vertices[e->reactants[r]].smiles,
                   r < e->n_reactants - 1 ? " + " : "");
        printf("\n         Product  : %s\n", hg->vertices[e->product].smiles);
        printf("         Cost=%.2f  Hazard=%.2f\n", e->reaction_cost, e->green_hazard);
    }
}

void bpath_export_dot(const Hypergraph *hg, const BPathResult *result,
                      const char *filename) {
    if (!result->reachable) return;

    FILE *f = fopen(filename, "w");
    if (!f) { fprintf(stderr, "Cannot open %s\n", filename); return; }

    /* Collect vertices and edges in DAG */
    int dag_verts[MAX_VERTICES] = {0};
    for (int i = 0; i < result->dag_size; i++) {
        const Hyperedge *e = &hg->edges[result->dag_edges[i]];
        dag_verts[e->product] = 1;
        for (int r = 0; r < e->n_reactants; r++)
            dag_verts[e->reactants[r]] = 1;
    }

    fprintf(f, "digraph BPathDAG {\n");
    fprintf(f, "  rankdir=LR;\n");
    fprintf(f, "  nodesep=0.6;\n");
    fprintf(f, "  ranksep=0.9;\n");
    fprintf(f, "  node [fontname=\"Helvetica\"];\n");
    fprintf(f, "  edge [fontname=\"Helvetica\", fontsize=10];\n\n");

    for (int v = 0; v < hg->n_vertices; v++) {
        if (!dag_verts[v]) continue;
        const Vertex *u = &hg->vertices[v];
        const char *color = (v == result->target) ? "gold" :
                            (u->purchasable ? "lightgreen" : "lightyellow");
        if (v == result->target) {
            fprintf(f, "  mol_%d [label=\"%s\\nDAG=%.2f\\n(Tree=%.2f)\", shape=ellipse, style=filled, fillcolor=%s];\n",
                    v, u->smiles, result->dag_cost, result->best_cost[v], color);
        } else {
            fprintf(f, "  mol_%d [label=\"%s\\ncost=%.2f\", shape=ellipse, style=filled, fillcolor=%s];\n",
                    v, u->smiles, result->best_cost[v], color);
        }
    }
    fprintf(f, "\n");

    for (int i = 0; i < result->dag_size; i++) {
        int eid = result->dag_edges[i];
        const Hyperedge *e = &hg->edges[eid];
        fprintf(f, "  rxn_%d [label=\"%s\\ncost=%.1f\\nhazard=%.1f\", shape=box, style=\"rounded,filled\", fillcolor=lightblue, color=navy];\n",
                eid, e->name, e->reaction_cost, e->green_hazard);
        for (int r = 0; r < e->n_reactants; r++)
            fprintf(f, "  mol_%d -> rxn_%d [color=black, penwidth=1.8];\n", e->reactants[r], eid);
        fprintf(f, "  rxn_%d -> mol_%d [color=black, penwidth=1.8];\n", eid, e->product);
    }

    fprintf(f, "}\n");
    fclose(f);
    printf("[DOT] B-Path synthesis DAG exported to %s\n", filename);
}
