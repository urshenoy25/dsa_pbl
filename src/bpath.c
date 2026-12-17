#include "bpath.h"
#include "ds/heap.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>

void bpath_solve(const Graph *g, int target, BPathResult *res) {
    int n = g->n_mols;
    double *cost = xmalloc(sizeof(double) * n);
    int *made_by = xmalloc(sizeof(int) * n);
    char *done = xcalloc(n, 1);
    int *need = xmalloc(sizeof(int) * (g->n_rxns > 0 ? g->n_rxns : 1));
    MinHeap heap;
    heap_init(&heap);

    for (int r = 0; r < g->n_rxns; r++) need[r] = g->rxns[r].n_reactants;
    for (int m = 0; m < n; m++) {
        cost[m] = INF;
        made_by[m] = -1;
        if (g->mols[m].purchasable) {
            cost[m] = g->mols[m].cost;
            heap_push(&heap, cost[m], m);
        }
    }

    while (!heap_empty(&heap)) {
        int u = heap_pop(&heap).value;
        if (done[u]) continue;            /* cycle guard + lazy deletion */
        done[u] = 1;
        if (u == target) break;

        for (ListNode *e = g->uses[u].head; e; e = e->next) {
            int id = e->value;
            if (--need[id] > 0) continue; /* AND rule: wait for all reactants */

            const Reaction *r = &g->rxns[id];
            double c = r->cost;
            for (int i = 0; i < r->n_reactants; i++) c += cost[r->reactants[i]];

            if (!done[r->product] && c < cost[r->product]) {
                cost[r->product] = c;
                made_by[r->product] = id;
                heap_push(&heap, c, r->product);
            }
        }
    }

    plan_init(&res->plan);
    res->reachable = done[target];
    res->tree_cost = cost[target];
    if (res->reachable) plan_build(g, target, made_by, &res->plan);

    heap_free(&heap);
    free(cost);
    free(made_by);
    free(done);
    free(need);
}

void bpath_print(const Graph *g, const BPathResult *res) {
    ui_heading("Proposed - B-Path hypergraph search");
    ui_note("A reaction fires only once every one of its reactants is ready.");

    if (!res->reachable) {
        printf("  ");
        ui_badge("NO PLAN EXISTS", UI_GREY);
        printf("  nothing can be assembled from the purchasable set\n");
        return;
    }

    printf("  ");
    ui_badge("EXECUTABLE", UI_GREEN);
    printf("  cost %s%.2f%s, hazard %s%.2f%s\n", UI_BOLD, res->plan.cost, UI_RESET,
           UI_BOLD, res->plan.hazard, UI_RESET);
    if (res->tree_cost > res->plan.cost + 1e-9)
        ui_note("Search cost was %.2f; a shared intermediate is reused, so the"
                " real plan costs %.2f.", res->tree_cost, res->plan.cost);
    plan_print(g, &res->plan);
}

void bpath_free(BPathResult *res) {
    plan_free(&res->plan);
}
