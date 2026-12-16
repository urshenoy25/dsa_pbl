/**
 * @file pareto_solver.c
 * @brief Multi-Objective Pareto-Front B-Path Search.
 *
 * Extends the B-Path solver to maintain a Non-Dominated Front at each vertex.
 * During hyperedge firing, we enumerate combinations of Pareto labels from
 * each reactant, compute combined (cost, hazard), prune dominated labels,
 * deduplicate identical (cost, hazard) points, and propagate surviving labels
 * to the product vertex up to a bounded worklist iteration cap.
 *
 * Also logs all dominated candidate (cost, hazard) pairs evaluated at the
 * target vertex so downstream visualization can plot dominated routes behind
 * the Pareto frontier.
 */
#include "pareto_solver.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>
#include <math.h>

#define PARETO_EPS 1e-6

/* ── Dominance check ─────────────────────────────────────────────────────── */
int pareto_dominates(const ParetoLabel *L1, const ParetoLabel *L2) {
    return (L1->cost <= L2->cost && L1->hazard <= L2->hazard) &&
           (L1->cost <  L2->cost || L1->hazard <  L2->hazard);
}

/* ── Log dominated target candidate (deduplicated) ───────────────────────── */
static void log_dominated_unique(ParetoResult *result, const ParetoLabel *label) {
    if (!result || !label) return;
    for (int i = 0; i < result->n_dominated; i++) {
        if (fabs(result->dominated[i].cost   - label->cost)   < PARETO_EPS &&
            fabs(result->dominated[i].hazard - label->hazard) < PARETO_EPS) {
            return;
        }
    }
    if (result->n_dominated < MAX_DOMINATED_LABELS) {
        result->dominated[result->n_dominated] = *label;
        result->dominated[result->n_dominated].valid = 1;
        result->n_dominated++;
    }
}

/* ── Add label to front, deduplicating and pruning dominated entries ─────── */
static int pareto_front_add_tracked(ParetoFront *front, const ParetoLabel *label,
                                    ParetoResult *track_target_result) {
    /* Reject exact duplicates or labels dominated by an existing entry */
    for (int i = 0; i < front->size; i++) {
        if (!front->labels[i].valid) continue;
        if (fabs(front->labels[i].cost   - label->cost)   < PARETO_EPS &&
            fabs(front->labels[i].hazard - label->hazard) < PARETO_EPS) {
            return 0; /* Identical (cost, hazard) — deduplicate */
        }
        if (pareto_dominates(&front->labels[i], label)) {
            if (track_target_result)
                log_dominated_unique(track_target_result, label);
            return 0; /* Dominated — reject */
        }
    }

    /* Remove any existing labels dominated by the new one */
    for (int i = 0; i < front->size; i++) {
        if (front->labels[i].valid &&
            pareto_dominates(label, &front->labels[i])) {
            if (track_target_result)
                log_dominated_unique(track_target_result, &front->labels[i]);
            front->labels[i].valid = 0;
        }
    }

    /* Append monotonically while space remains so parent_label indices stay stable */
    if (front->size < MAX_PARETO_LABELS) {
        int slot = front->size++;
        front->labels[slot] = *label;
        front->labels[slot].valid = 1;
        return 1;
    }

    /* Fallback if front reached capacity: reuse first pruned slot */
    for (int i = 0; i < MAX_PARETO_LABELS; i++) {
        if (!front->labels[i].valid) {
            front->labels[i] = *label;
            front->labels[i].valid = 1;
            return 1;
        }
    }
    return 0; /* Front full */
}

int pareto_front_add(ParetoFront *front, const ParetoLabel *label) {
    return pareto_front_add_tracked(front, label, NULL);
}

/* ── Initialize all fronts ───────────────────────────────────────────────── */
static void init_result(ParetoResult *result, const Hypergraph *hg) {
    result->target_front_size = 0;
    result->n_pareto          = 0;
    result->n_dominated       = 0;
    for (int v = 0; v < hg->n_vertices; v++) {
        result->fronts[v].size = 0;
        for (int j = 0; j < MAX_PARETO_LABELS; j++)
            result->fronts[v].labels[j].valid = 0;
    }
    for (int e = 0; e < hg->n_edges; e++)
        result->unreached_count[e] = hg->edges[e].n_reactants;
}

/* ── Pareto B-Path Solver ────────────────────────────────────────────────── */
void pareto_solve(const Hypergraph *hg, int target_id, ParetoResult *result) {
    result->target = target_id;
    init_result(result, hg);

    const int queue_cap = MAX_VERTICES * 4;
    int worklist[MAX_VERTICES * 4];
    int whead = 0, wtail = 0;
    int in_worklist[MAX_VERTICES] = {0};

    /* Seed purchasable molecules: each gets a single-label front */
    for (int v = 0; v < hg->n_vertices; v++) {
        if (hg->vertices[v].purchasable) {
            ParetoLabel seed;
            memset(&seed, 0, sizeof(seed));
            seed.cost      = hg->vertices[v].buy_cost;
            seed.hazard    = hg->vertices[v].buy_hazard;
            seed.edge_used = -1;
            seed.valid     = 1;
            for (int r = 0; r < MAX_REACTANTS; r++) seed.parent_label[r] = -1;
            snprintf(seed.last_rxn, sizeof(seed.last_rxn), "BUY:%.59s",
                     hg->vertices[v].smiles);

            pareto_front_add_tracked(&result->fronts[v], &seed,
                                     (v == target_id) ? result : NULL);
            if (!in_worklist[v]) {
                worklist[wtail] = v;
                wtail = (wtail + 1) % queue_cap;
                in_worklist[v] = 1;
            }
        }
    }

    const int max_worklist_pops = hg->n_vertices * 20;
    int pops = 0;

    /* Bounded worklist loop */
    while (whead != wtail && pops < max_worklist_pops) {
        int u = worklist[whead];
        whead = (whead + 1) % queue_cap;
        in_worklist[u] = 0;
        pops++;

        /* For each outgoing hyperedge e where u ∈ T(e) */
        for (int i = hg->fwd_start[u]; i < hg->fwd_start[u + 1]; i++) {
            int eid = hg->fwd_adj[i];
            const Hyperedge *e = &hg->edges[eid];

            /* Check if ALL reactants now have non-empty Pareto fronts */
            int all_ready = 1;
            for (int r = 0; r < e->n_reactants; r++) {
                if (result->fronts[e->reactants[r]].size == 0) {
                    all_ready = 0;
                    break;
                }
            }
            if (!all_ready) continue;

            int product = e->product;
            int updated = 0;

            /* Gather valid labels from each reactant's front */
            int nr = e->n_reactants;
            const ParetoFront *rfront[MAX_REACTANTS];
            int valid_counts[MAX_REACTANTS];
            int label_map[MAX_REACTANTS][MAX_PARETO_LABELS];
            for (int r = 0; r < nr; r++) {
                rfront[r] = &result->fronts[e->reactants[r]];
                int cnt = 0;
                for (int j = 0; j < rfront[r]->size; j++) {
                    if (rfront[r]->labels[j].valid)
                        label_map[r][cnt++] = j;
                }
                valid_counts[r] = cnt;
            }

            /* Skip if any reactant has 0 valid labels */
            int empty_reactant = 0;
            for (int r = 0; r < nr; r++) {
                if (valid_counts[r] == 0) { empty_reactant = 1; break; }
            }
            if (empty_reactant) continue;

            /* Iterate over all combinations (product of valid_counts[]) */
            int idx[MAX_REACTANTS] = {0};
            while (1) {
                ParetoLabel combined;
                memset(&combined, 0, sizeof(combined));
                combined.cost      = e->reaction_cost;
                combined.hazard    = e->green_hazard;
                combined.edge_used = eid;
                combined.valid     = 1;
                for (int r = 0; r < MAX_REACTANTS; r++) combined.parent_label[r] = -1;
                snprintf(combined.last_rxn, sizeof(combined.last_rxn), "%.63s",
                         e->name);

                for (int r = 0; r < nr; r++) {
                    int j = label_map[r][idx[r]];
                    combined.parent_label[r] = j;
                    combined.cost   += rfront[r]->labels[j].cost;
                    combined.hazard += rfront[r]->labels[j].hazard;
                }

                if (pareto_front_add_tracked(&result->fronts[product], &combined,
                                             (product == target_id) ? result : NULL))
                    updated = 1;

                /* Advance indices (odometer-style) */
                int carry = 1;
                for (int r = nr - 1; r >= 0 && carry; r--) {
                    idx[r] += carry;
                    if (idx[r] >= valid_counts[r]) { idx[r] = 0; carry = 1; }
                    else carry = 0;
                }
                if (carry) break; /* All combinations exhausted */
            }

            /* If product's front was updated, add it to the worklist */
            if (updated && !in_worklist[product]) {
                worklist[wtail] = product;
                wtail = (wtail + 1) % queue_cap;
                in_worklist[product] = 1;
            }
        }
    }

    /* Collect final Pareto front for target */
    result->target_front_size = 0;
    const ParetoFront *tf = &result->fronts[target_id];
    for (int j = 0; j < tf->size && result->target_front_size < MAX_PARETO_FRONT; j++) {
        if (tf->labels[j].valid)
            result->target_front[result->target_front_size++] = tf->labels[j];
    }
    result->n_pareto = result->target_front_size;
}

/* ── Print Pareto front ──────────────────────────────────────────────────── */
void pareto_print_result(const Hypergraph *hg, const ParetoResult *result) {
    printf("\n=== [INNOVATION] Multi-Objective Pareto Front ===\n");
    printf("  Target: %s\n", hg->vertices[result->target].smiles);
    printf("  Non-dominated solutions: %d (dominated candidates logged: %d)\n\n",
           result->target_front_size, result->n_dominated);

    if (result->target_front_size == 0) {
        printf("  No synthesizable route found.\n");
        return;
    }

    printf("  %-6s %-12s %-14s %-14s  %s\n",
           "Route", "Econ Cost", "Green Hazard", "Recommendation", "Final Reaction");
    printf("  %s\n", "----------------------------------------------------------------------------------");

    /* Sort by cost for display */
    ParetoLabel sorted[MAX_PARETO_FRONT];
    int n = result->target_front_size;
    memcpy(sorted, result->target_front, sizeof(ParetoLabel) * n);
    for (int i = 0; i < n - 1; i++)
        for (int j = i + 1; j < n; j++)
            if (sorted[j].cost < sorted[i].cost) {
                ParetoLabel tmp = sorted[i]; sorted[i] = sorted[j]; sorted[j] = tmp;
            }

    double min_cost   = sorted[0].cost;
    double min_hazard = sorted[0].hazard;
    for (int i = 1; i < n; i++) {
        if (sorted[i].cost   < min_cost)   min_cost   = sorted[i].cost;
        if (sorted[i].hazard < min_hazard) min_hazard = sorted[i].hazard;
    }

    for (int i = 0; i < n; i++) {
        const char *rec = "balanced";
        if (sorted[i].cost   <= min_cost   * 1.05) rec = "CHEAPEST";
        if (sorted[i].hazard <= min_hazard * 1.05) rec = "GREENEST";
        printf("  %-6d %-12.4f %-14.4f %-14s  %s\n",
               i + 1, sorted[i].cost, sorted[i].hazard, rec, sorted[i].last_rxn);
    }
    printf("\n  Interpretation: routes toward upper-left of the Pareto front\n");
    printf("  are cheaper but more hazardous; lower-right routes are greener\n");
    printf("  but more expensive. No single route dominates all others.\n");
}

/* ── Export Pareto front to CSV ──────────────────────────────────────────── */
void pareto_export_csv(const ParetoResult *result, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) { fprintf(stderr, "Cannot open %s\n", filename); return; }
    fprintf(f, "route_id,economic_cost,green_hazard,last_rxn\n");
    for (int i = 0; i < result->target_front_size; i++) {
        fprintf(f, "%d,%.6f,%.6f,\"%s\"\n",
                i + 1,
                result->target_front[i].cost,
                result->target_front[i].hazard,
                result->target_front[i].last_rxn);
    }
    fclose(f);
    printf("[CSV] Pareto front exported to %s\n", filename);
}

/* ── Export dominated target candidates to CSV ───────────────────────────── */
void pareto_export_dominated_csv(const ParetoResult *result, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) { fprintf(stderr, "Cannot open %s\n", filename); return; }
    fprintf(f, "route_id,economic_cost,green_hazard,last_rxn\n");
    for (int i = 0; i < result->n_dominated; i++) {
        fprintf(f, "%d,%.6f,%.6f,\"%s\"\n",
                i + 1,
                result->dominated[i].cost,
                result->dominated[i].hazard,
                result->dominated[i].last_rxn);
    }
    fclose(f);
    printf("[CSV] Dominated candidates exported to %s (%d entries)\n",
           filename, result->n_dominated);
}

/* ── Backtrack and export a single Pareto route DAG to Graphviz DOT ──────── */
void pareto_export_route_dot(const Hypergraph *hg, const ParetoResult *res,
                             int route_idx, const char *filename) {
    if (!hg || !res || !filename) return;
    if (route_idx < 0 || route_idx >= res->target_front_size) {
        fprintf(stderr, "[pareto] Invalid route_idx %d\n", route_idx);
        return;
    }

    int vertex_seen[MAX_VERTICES] = {0};
    int edge_seen[MAX_HYPEREDGES] = {0};
    const ParetoLabel *vertex_label[MAX_VERTICES] = {0};
    int route_edges[MAX_HYPEREDGES];
    int n_route_edges = 0;

    int stack_v[MAX_VERTICES];
    const ParetoLabel *stack_lbl[MAX_VERTICES];
    int top = 0;

    stack_v[top]   = res->target;
    stack_lbl[top] = &res->target_front[route_idx];
    top++;

    while (top > 0) {
        top--;
        int v = stack_v[top];
        const ParetoLabel *lbl = stack_lbl[top];
        if (!lbl || vertex_seen[v]) continue;

        vertex_seen[v]  = 1;
        vertex_label[v] = lbl;

        int eid = lbl->edge_used;
        if (eid < 0 || eid >= hg->n_edges) continue;

        if (!edge_seen[eid]) {
            edge_seen[eid] = 1;
            route_edges[n_route_edges++] = eid;
        }

        const Hyperedge *e = &hg->edges[eid];
        for (int r = 0; r < e->n_reactants; r++) {
            int rid  = e->reactants[r];
            int pidx = lbl->parent_label[r];
            if (!vertex_seen[rid] && pidx >= 0 && pidx < res->fronts[rid].size &&
                top < MAX_VERTICES) {
                stack_v[top]   = rid;
                stack_lbl[top] = &res->fronts[rid].labels[pidx];
                top++;
            }
        }
    }

    FILE *f = fopen(filename, "w");
    if (!f) { fprintf(stderr, "Cannot open %s\n", filename); return; }

    fprintf(f, "digraph ParetoRouteDAG {\n");
    fprintf(f, "  rankdir=LR;\n");
    fprintf(f, "  nodesep=0.6;\n");
    fprintf(f, "  ranksep=0.9;\n");
    fprintf(f, "  node [fontname=\"Helvetica\"];\n");
    fprintf(f, "  edge [fontname=\"Helvetica\", fontsize=10];\n\n");

    for (int v = 0; v < hg->n_vertices; v++) {
        if (!vertex_seen[v] || !vertex_label[v]) continue;
        const Vertex *u = &hg->vertices[v];
        const char *color = (v == res->target) ? "gold" :
                            (u->purchasable ? "lightgreen" : "lightyellow");
        fprintf(f, "  mol_%d [label=\"%s\\ncost=%.2f, haz=%.2f\", shape=ellipse, style=filled, fillcolor=%s];\n",
                v, u->smiles, vertex_label[v]->cost, vertex_label[v]->hazard, color);
    }
    fprintf(f, "\n");

    for (int i = n_route_edges - 1; i >= 0; i--) {
        int eid = route_edges[i];
        const Hyperedge *e = &hg->edges[eid];
        fprintf(f, "  rxn_%d [label=\"%s\\ncost=%.1f\\nhazard=%.1f\", shape=box, style=\"rounded,filled\", fillcolor=lightblue, color=navy];\n",
                eid, e->name, e->reaction_cost, e->green_hazard);
        for (int r = 0; r < e->n_reactants; r++)
            fprintf(f, "  mol_%d -> rxn_%d [color=black, penwidth=1.8];\n", e->reactants[r], eid);
        fprintf(f, "  rxn_%d -> mol_%d [color=black, penwidth=1.8];\n", eid, e->product);
    }

    fprintf(f, "}\n");
    fclose(f);
    printf("[DOT] Pareto route #%d exported to %s\n", route_idx + 1, filename);
}
