/**
 * @file dijkstra_flat.c
 * @brief Flattened-graph Dijkstra baseline solver.
 *
 * FLATTENING: hyperedge e = ({u1,...,uk}, v, cost) becomes k flat edges
 * ui → v each with weight reaction_cost(e). The solver then runs standard
 * Dijkstra. After computing shortest paths, we validate by checking that
 * every co-reactant in each selected reaction is itself reachable from S.
 */
#include "dijkstra_flat.h"
#include <stdio.h>
#include <string.h>

void dijkstra_flat_solve(const Hypergraph *hg, int target_id, DijkstraResult *result) {
    int V = hg->n_vertices;

    /* --- Initialize --- */
    for (int v = 0; v < V; v++) {
        result->best_cost[v]    = DIJKSTRA_INF;
        result->predecessor[v]  = -1;
        result->pred_edge[v]    = -1;
        result->visited[v]      = 0;
    }
    result->target    = target_id;
    result->reachable = 0;
    result->valid     = 0;

    MinHeap *heap = min_heap_create(V);
    if (!heap) { fprintf(stderr, "dijkstra: heap alloc failed\n"); return; }

    /* Seed heap with all purchasable molecules */
    for (int v = 0; v < V; v++) {
        if (hg->vertices[v].purchasable) {
            result->best_cost[v] = hg->vertices[v].buy_cost;
            min_heap_insert(heap, v, result->best_cost[v], hg->vertices[v].buy_hazard);
        }
    }

    /* --- Main Dijkstra loop --- */
    while (!min_heap_empty(heap)) {
        HeapNode cur;
        min_heap_extract_min(heap, &cur);
        int u = cur.vertex;

        if (result->visited[u]) continue;
        result->visited[u] = 1;

        if (u == target_id) break; /* Found target */

        /*
         * FLATTENING: for each hyperedge e where u is a reactant,
         * treat the edge as a flat directed edge u → h(e) with weight
         * reaction_cost(e). Ignore all other reactants (this is the flaw).
         */
        for (int i = hg->fwd_start[u]; i < hg->fwd_start[u + 1]; i++) {
            int eid = hg->fwd_adj[i];
            const Hyperedge *e = &hg->edges[eid];
            int v = e->product;

            double new_cost = result->best_cost[u] + e->reaction_cost;
            if (new_cost < result->best_cost[v]) {
                result->best_cost[v]   = new_cost;
                result->predecessor[v] = u;
                result->pred_edge[v]   = eid;

                if (min_heap_contains(heap, v))
                    min_heap_decrease_key(heap, v, new_cost, e->green_hazard);
                else
                    min_heap_insert(heap, v, new_cost, e->green_hazard);
            }
        }
    }

    result->reachable = result->visited[target_id];
    if (result->reachable)
        result->valid = dijkstra_validate_route(hg, result);

    min_heap_destroy(heap);
}

int dijkstra_validate_route(const Hypergraph *hg, const DijkstraResult *result) {
    if (!result->reachable) return 0;

    /*
     * Walk the chosen synthesis plan from target back to purchasable sources,
     * verifying that EVERY reactant (and co-reactant subtree) is reachable
     * from purchasable starting materials with no missing co-reactants.
     */
    int checked[MAX_VERTICES] = {0};
    int stack[MAX_VERTICES];
    int top = 0;

    stack[top++] = result->target;
    checked[result->target] = 1;

    while (top > 0) {
        int cur = stack[--top];
        if (!result->visited[cur]) {
            return 0;
        }
        int pred = result->predecessor[cur];
        int eid  = result->pred_edge[cur];
        if (pred == -1 || eid < 0) {
            if (!hg->vertices[cur].purchasable) {
                return 0;
            }
            continue;
        }
        const Hyperedge *e = &hg->edges[eid];
        for (int r = 0; r < e->n_reactants; r++) {
            int reactant = e->reactants[r];
            if (!result->visited[reactant]) {
                return 0; /* Co-reactant never reached — INVALID */
            }
            if (!checked[reactant] && top < MAX_VERTICES) {
                checked[reactant] = 1;
                stack[top++] = reactant;
            }
        }
    }
    return 1;
}

void dijkstra_print_result(const Hypergraph *hg, const DijkstraResult *result) {
    printf("\n=== [BASELINE] Flattened Dijkstra Result ===\n");
    if (!result->reachable) {
        printf("  Target '%s' is UNREACHABLE from purchasable set.\n",
               hg->vertices[result->target].smiles);
        return;
    }
    printf("  Target : %s\n", hg->vertices[result->target].smiles);
    printf("  Cost   : %.4f\n", result->best_cost[result->target]);
    printf("  Valid  : %s\n", result->valid ? "YES (all co-reactants reachable)"
                                             : "NO  *** CHEMICALLY INVALID — co-reactant missing ***");

    printf("  Route  : ");
    /* Reconstruct path */
    int path[MAX_VERTICES], plen = 0;
    int cur = result->target;
    while (cur != -1) {
        path[plen++] = cur;
        cur = result->predecessor[cur];
    }
    for (int i = plen - 1; i >= 0; i--)
        printf("%s%s", hg->vertices[path[i]].smiles, i > 0 ? " -> " : "\n");

    /* Print reactions used */
    cur = result->target;
    printf("  Reactions used:\n");
    while (result->predecessor[cur] != -1) {
        int eid = result->pred_edge[cur];
        if (eid < 0) break;
        const Hyperedge *e = &hg->edges[eid];
        printf("    %s  (cost=%.2f, hazard=%.2f)\n",
               e->name, e->reaction_cost, e->green_hazard);
        cur = result->predecessor[cur];
    }
}

void dijkstra_export_dot(const Hypergraph *hg, const DijkstraResult *result,
                         const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) { fprintf(stderr, "Cannot open %s\n", filename); return; }

    fprintf(f, "digraph DijkstraPath {\n");
    fprintf(f, "  rankdir=LR;\n");
    fprintf(f, "  nodesep=0.6;\n");
    fprintf(f, "  ranksep=0.9;\n");
    fprintf(f, "  node [fontname=\"Helvetica\"];\n");
    fprintf(f, "  edge [fontname=\"Helvetica\", fontsize=10];\n\n");

    /* Collect vertices on path and all reactants of reactions on path */
    int on_path[MAX_VERTICES] = {0};
    int in_graph[MAX_VERTICES] = {0};
    int path_edges[MAX_VERTICES];
    int path_preds[MAX_VERTICES];
    int path_cur[MAX_VERTICES];
    int n_steps = 0;

    int cur = result->target;
    while (cur != -1 && n_steps < MAX_VERTICES) {
        on_path[cur] = 1;
        in_graph[cur] = 1;
        int pred = result->predecessor[cur];
        int eid  = result->pred_edge[cur];
        if (pred != -1 && eid >= 0) {
            path_cur[n_steps]   = cur;
            path_preds[n_steps] = pred;
            path_edges[n_steps] = eid;
            n_steps++;
            const Hyperedge *e = &hg->edges[eid];
            for (int r = 0; r < e->n_reactants; r++) {
                in_graph[e->reactants[r]] = 1;
            }
        }
        cur = pred;
    }

    /* Emit molecule nodes */
    for (int v = 0; v < hg->n_vertices; v++) {
        if (!in_graph[v]) continue;
        const Vertex *u = &hg->vertices[v];
        const char *fill = "white";
        const char *border = "black";
        if (!result->visited[v]) {
            fill = "mistyrose";
            border = "red";
        } else if (v == result->target) {
            fill = result->valid ? "gold" : "orange";
        } else if (u->purchasable) {
            fill = "lightgreen";
        } else if (on_path[v]) {
            fill = "lightyellow";
        }
        fprintf(f, "  mol_%d [label=\"%s\", shape=ellipse, style=filled, fillcolor=%s, color=%s];\n",
                v, u->smiles, fill, border);
    }
    fprintf(f, "\n");

    /* Emit reaction box nodes and explicit reactant/product edges */
    for (int s = n_steps - 1; s >= 0; s--) {
        int eid  = path_edges[s];
        int pred = path_preds[s];
        int prod = path_cur[s];
        const Hyperedge *e = &hg->edges[eid];

        int step_invalid = 0;
        for (int r = 0; r < e->n_reactants; r++) {
            if (!result->visited[e->reactants[r]]) {
                step_invalid = 1;
                break;
            }
        }

        const char *rfill   = step_invalid ? "mistyrose" : "lightblue";
        const char *rborder = step_invalid ? "red"       : "navy";
        fprintf(f, "  rxn_%d [label=\"%s\\ncost=%.1f\\nhazard=%.1f\", shape=box, style=\"rounded,filled\", fillcolor=%s, color=%s];\n",
                eid, e->name, e->reaction_cost, e->green_hazard, rfill, rborder);

        for (int r = 0; r < e->n_reactants; r++) {
            int rid = e->reactants[r];
            if (!result->visited[rid]) {
                fprintf(f, "  mol_%d -> rxn_%d [color=red, style=dashed, penwidth=2, label=\"MISSING CO-REACTANT\", fontcolor=red];\n",
                        rid, eid);
            } else if (rid == pred) {
                fprintf(f, "  mol_%d -> rxn_%d [color=black, penwidth=2];\n",
                        rid, eid);
            } else {
                fprintf(f, "  mol_%d -> rxn_%d [color=gray40, style=dotted, penwidth=1.5];\n",
                        rid, eid);
            }
        }
        fprintf(f, "  rxn_%d -> mol_%d [color=%s, penwidth=2];\n",
                eid, prod, step_invalid ? "red" : "black");
    }

    fprintf(f, "}\n");
    fclose(f);
    printf("[DOT] Dijkstra path exported to %s\n", filename);
}
