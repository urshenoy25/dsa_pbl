#include "scenarios.h"
#include "bpath.h"
#include "dijkstra.h"
#include "graph.h"

#include <math.h>
#include <stdio.h>

static const char *TITLES[N_SCENARIOS + 1] = {
    "",
    "T1 Dijkstra trap: cheap reaction needs an unavailable co-reactant",
    "T2 Reversible reaction A <-> B: search must not loop forever",
    "T3 Unreachable target: nothing produces it",
    "T4 Partial AND-node: one reactant can never be made",
    "T5 Convergent route: a path cannot describe two branches joining",
};

static void add_rxn(Graph *g, const char *name, int a, int b, int product,
                    double cost, double hazard) {
    int reactants[2] = {a, b};
    graph_add_reaction(g, name, reactants, b < 0 ? 1 : 2, product, cost, hazard);
}

/* Builds the network for scenario id and returns the target molecule id. */
static int build(int id, Graph *g) {
    int A, B, C, M, P1, P2, T, U, X;
    switch (id) {
    case 1:
        A = graph_add_molecule(g, "A", NULL, 1, 1.0, 0.5);
        X = graph_add_molecule(g, "X (unavailable)", NULL, 0, 0, 0);
        B = graph_add_molecule(g, "B", NULL, 1, 1.5, 0.3);
        T = graph_add_molecule(g, "T", NULL, 0, 0, 0);
        add_rxn(g, "R1 cheap A+X", A, X, T, 2.0, 1.0);
        add_rxn(g, "R2 valid A+B", A, B, T, 10.0, 0.4);
        return T;
    case 2:
        A = graph_add_molecule(g, "A", NULL, 1, 1.0, 0.2);
        B = graph_add_molecule(g, "B", NULL, 0, 0, 0);
        T = graph_add_molecule(g, "T", NULL, 0, 0, 0);
        add_rxn(g, "A->B", A, -1, B, 2.0, 0.3);
        add_rxn(g, "B->A", B, -1, A, 1.0, 0.1);
        add_rxn(g, "B->T", B, -1, T, 5.0, 0.6);
        return T;
    case 3:
        A = graph_add_molecule(g, "A", NULL, 1, 1.0, 0.1);
        B = graph_add_molecule(g, "B", NULL, 1, 2.0, 0.2);
        C = graph_add_molecule(g, "C", NULL, 0, 0, 0);
        T = graph_add_molecule(g, "T (isolated)", NULL, 0, 0, 0);
        add_rxn(g, "A+B->C", A, B, C, 3.0, 0.5);
        return T;
    case 4:
        A = graph_add_molecule(g, "A", NULL, 1, 1.0, 0.2);
        U = graph_add_molecule(g, "U (unavailable)", NULL, 0, 0, 0);
        T = graph_add_molecule(g, "T", NULL, 0, 0, 0);
        add_rxn(g, "A+U->T", A, U, T, 3.0, 0.4);
        return T;
    default:
        M = graph_add_molecule(g, "M (shared)", NULL, 1, 5.0, 1.0);
        P1 = graph_add_molecule(g, "P1", NULL, 0, 0, 0);
        P2 = graph_add_molecule(g, "P2", NULL, 0, 0, 0);
        T = graph_add_molecule(g, "T", NULL, 0, 0, 0);
        add_rxn(g, "M->P1", M, -1, P1, 1.0, 0.3);
        add_rxn(g, "M->P2", M, -1, P2, 1.0, 0.3);
        add_rxn(g, "P1+P2->T", P1, P2, T, 2.0, 0.5);
        return T;
    }
}

static int near(double a, double b) {
    return fabs(a - b) < 1e-6;
}

int scenario_run(int id, int verbose) {
    Graph g;
    graph_init(&g);
    int target = build(id, &g);

    DijkstraResult d;
    BPathResult b;
    dijkstra_solve(&g, target, &d);
    bpath_solve(&g, target, &b);

    int pass = 0;
    switch (id) {
    case 1:
        pass = d.verdict == ROUTE_IMPOSSIBLE && b.reachable && near(b.plan.cost, 12.5);
        break;
    case 2:
        pass = d.verdict == ROUTE_EXECUTABLE && b.reachable && near(b.plan.cost, 8.0);
        break;
    case 3:
        pass = !d.reachable && !b.reachable;
        break;
    case 4:
        pass = d.verdict == ROUTE_IMPOSSIBLE && !b.reachable;
        break;
    case 5:
        /* every reactant is obtainable, yet Dijkstra's path misses the step
         * that makes P1, so its 8.00 undercuts the real plan cost of 9.00 */
        pass = d.verdict == ROUTE_INCOMPLETE && d.cost < b.plan.cost &&
               b.reachable && near(b.tree_cost, 14.0) && near(b.plan.cost, 9.0);
        break;
    }

    if (verbose) {
        printf("\n----------------------------------------------------------------\n");
        printf("%s\n", TITLES[id]);
        printf("----------------------------------------------------------------\n");
        dijkstra_print(&g, &d);
        bpath_print(&g, &b);
        if (id == 1 || id == 5) {
            char path[64];
            snprintf(path, sizeof(path), "output/T%d_dijkstra.dot", id);
            export_dot(&g, &d.route, target, d.makeable, path);
            snprintf(path, sizeof(path), "output/T%d_bpath.dot", id);
            export_dot(&g, &b.plan.steps, target, NULL, path);
        }
        printf("\n  Result: %s\n", pass ? "PASS" : "FAIL");
    }

    dijkstra_free(&d);
    bpath_free(&b);
    graph_free(&g);
    return pass;
}

int scenarios_run_all(void) {
    int passed = 0;
    for (int id = 1; id <= N_SCENARIOS; id++) passed += scenario_run(id, 1);
    printf("\nScenarios passed: %d / %d\n", passed, N_SCENARIOS);
    return passed;
}
