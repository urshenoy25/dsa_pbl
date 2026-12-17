#include "dijkstra.h"
#include "ds/heap.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>

const char *route_verdict_text(RouteVerdict v) {
    if (v == ROUTE_EXECUTABLE) return "YES - a complete plan";
    if (v == ROUTE_INCOMPLETE)
        return "PARTLY - steps are missing, so the cost above is too low";
    return "NO - uses a reactant that can never be made";
}

/* Walk the route in order. A reactant must already be bought or made by an
 * earlier step, otherwise the route is incomplete (or impossible). */
static RouteVerdict judge_route(const Graph *g, const DijkstraResult *res) {
    char *have = xcalloc(g->n_mols, 1);
    RouteVerdict verdict = ROUTE_EXECUTABLE;

    for (int m = 0; m < g->n_mols; m++) have[m] = (char)g->mols[m].purchasable;
    for (int i = 0; i < res->route.size; i++) {
        const Reaction *r = &g->rxns[res->route.data[i]];
        for (int j = 0; j < r->n_reactants; j++) {
            int m = r->reactants[j];
            if (!res->makeable[m]) verdict = ROUTE_IMPOSSIBLE;
            else if (!have[m] && verdict == ROUTE_EXECUTABLE) verdict = ROUTE_INCOMPLETE;
        }
        have[r->product] = 1;
    }

    free(have);
    return verdict;
}

void dijkstra_solve(const Graph *g, int target, DijkstraResult *res) {
    int n = g->n_mols;
    double *dist = xmalloc(sizeof(double) * n);
    int *via_rxn = xmalloc(sizeof(int) * n);   /* reaction used to reach m */
    int *via_mol = xmalloc(sizeof(int) * n);   /* the ONE reactant we came from */
    char *done = xcalloc(n, 1);
    MinHeap heap;
    heap_init(&heap);

    for (int m = 0; m < n; m++) {
        dist[m] = INF;
        via_rxn[m] = via_mol[m] = -1;
        if (g->mols[m].purchasable) {
            dist[m] = g->mols[m].cost;
            heap_push(&heap, dist[m], m);
        }
    }

    while (!heap_empty(&heap)) {
        int u = heap_pop(&heap).value;
        if (done[u]) continue;            /* old copy left by lazy deletion */
        done[u] = 1;
        if (u == target) break;

        for (ListNode *e = g->uses[u].head; e; e = e->next) {
            const Reaction *r = &g->rxns[e->value];
            double d = dist[u] + r->cost; /* other reactants are ignored! */
            if (d < dist[r->product]) {
                dist[r->product] = d;
                via_rxn[r->product] = e->value;
                via_mol[r->product] = u;
                heap_push(&heap, d, r->product);
            }
        }
    }

    vec_init(&res->route);
    res->makeable = xmalloc(n > 0 ? n : 1);
    graph_makeable(g, res->makeable);
    res->reachable = done[target];
    res->cost = dist[target];
    res->verdict = ROUTE_EXECUTABLE;

    if (res->reachable) {
        /* walk back from the target, then reverse to get synthesis order */
        IntVec back;
        vec_init(&back);
        for (int m = target; via_rxn[m] >= 0; m = via_mol[m]) vec_push(&back, via_rxn[m]);
        for (int i = back.size - 1; i >= 0; i--) vec_push(&res->route, back.data[i]);
        vec_free(&back);
        res->verdict = judge_route(g, res);
    }

    heap_free(&heap);
    free(dist);
    free(via_rxn);
    free(via_mol);
    free(done);
}

static const char *verdict_colour(RouteVerdict v) {
    if (v == ROUTE_EXECUTABLE) return UI_GREEN;
    if (v == ROUTE_INCOMPLETE) return UI_YELLOW;
    return UI_RED;
}

static const char *verdict_word(RouteVerdict v) {
    if (v == ROUTE_EXECUTABLE) return "EXECUTABLE";
    if (v == ROUTE_INCOMPLETE) return "INCOMPLETE";
    return "IMPOSSIBLE";
}

void dijkstra_print(const Graph *g, const DijkstraResult *res) {
    ui_heading("Baseline - flattened Dijkstra");
    ui_note("Pretends each reaction is separate one-reactant edges.");

    if (!res->reachable) {
        printf("  ");
        ui_badge("UNREACHABLE", UI_GREY);
        printf("  no path to the target at all\n");
        return;
    }

    printf("  ");
    ui_badge(verdict_word(res->verdict), verdict_colour(res->verdict));
    printf("  claims cost %s%.2f%s\n", UI_BOLD, res->cost, UI_RESET);
    ui_note("%s", route_verdict_text(res->verdict));

    char *have = xcalloc(g->n_mols, 1);   /* bought or made by an earlier step */
    for (int m = 0; m < g->n_mols; m++) have[m] = (char)g->mols[m].purchasable;
    for (int i = 0; i < res->route.size; i++) {
        const Reaction *r = &g->rxns[res->route.data[i]];
        ui_reveal();
        printf("    %s%d.%s ", UI_CYAN, i + 1, UI_RESET);
        graph_print_reaction(g, res->route.data[i]);
        for (int j = 0; j < r->n_reactants; j++) {
            int m = r->reactants[j];
            if (!res->makeable[m])
                printf("       %s%s %s can never be bought or made%s\n", UI_RED,
                       ui_fancy() ? "✗" : "!!", g->mols[m].name, UI_RESET);
            else if (!have[m])
                printf("       %s%s %s is needed but no step makes it%s\n", UI_YELLOW,
                       ui_fancy() ? "⚠" : "??", g->mols[m].name, UI_RESET);
        }
        have[r->product] = 1;
    }
    free(have);
}

void dijkstra_free(DijkstraResult *res) {
    vec_free(&res->route);
    free(res->makeable);
    res->makeable = NULL;
}
