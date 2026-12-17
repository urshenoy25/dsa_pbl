#include "benchmark.h"
#include "bpath.h"
#include "dijkstra.h"
#include "graph.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>

#define QUERIES 30

/* xorshift32: tiny portable random generator (rand() differs between OSes) */
static unsigned int rng_state = 42;
static int rng(int n) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (int)(rng_state % (unsigned int)n);
}

/* Molecules 0..P-1 can be bought, P..P+D-1 are dead ends (never produced),
 * the rest are intermediates made from lower-numbered molecules.
 * Reactions that use a dead end are made cheap to tempt Dijkstra. */
static void build_random(Graph *g, int n_mols) {
    int n_buy = n_mols / 5;
    int n_dead = n_mols / 50;
    char name[NAME_LEN];

    for (int m = 0; m < n_mols; m++) {
        snprintf(name, sizeof(name), "M%d", m);
        int buy = m < n_buy;
        graph_add_molecule(g, name, NULL, buy, buy ? 1 + rng(40) / 10.0 : 0,
                           buy ? rng(50) / 10.0 : 0);
    }

    for (int m = n_buy + n_dead; m < n_mols; m++) {
        int ways = 1 + rng(3);
        for (int w = 0; w < ways; w++) {
            int reactants[3];
            int k = 2 + rng(2);
            int trap = 0;
            for (int i = 0; i < k; i++) {
                reactants[i] = rng(m);
                if (reactants[i] >= n_buy && reactants[i] < n_buy + n_dead) trap = 1;
            }
            snprintf(name, sizeof(name), "R%d", g->n_rxns);
            double cost = trap ? 0.2 + rng(5) / 10.0 : 1 + rng(50) / 10.0;
            graph_add_reaction(g, name, reactants, k, m, cost, rng(50) / 10.0);
        }
    }
}

void benchmark_run(const char *csv_path) {
    const int sizes[] = {1000, 5000, 20000, 50000};
    const int n_sizes = 4;

    FILE *csv = fopen(csv_path, "w");
    if (csv)
        fprintf(csv, "molecules,reactions,dijkstra_ms,bpath_ms,dijkstra_impossible_pct,"
                     "dijkstra_incomplete_pct,bpath_found_pct,adjlist_kb,matrix_kb\n");

    printf("\n%-9s %-9s %-12s %-10s %-13s %-13s %-13s %-11s %s\n", "Molecules", "Reactions",
           "Dijkstra ms", "BPath ms", "D impossible", "D incomplete", "BPath found%",
           "AdjList KB", "Matrix KB");

    rng_state = 42;
    for (int s = 0; s < n_sizes; s++) {
        Graph g;
        graph_init(&g);

        char label[48];
        snprintf(label, sizeof(label), "building %d molecules", sizes[s]);
        ui_spin(label);
        build_random(&g, sizes[s]);
        ui_spin_clear();     /* the table row replaces it */

        double d_ms = 0, b_ms = 0;
        int d_impossible = 0, d_incomplete = 0, d_found = 0, b_found = 0;
        for (int q = 0; q < QUERIES; q++) {
            snprintf(label, sizeof(label), "%d molecules", g.n_mols);
            ui_progress(label, q, QUERIES);
            int target = g.n_mols / 2 + rng(g.n_mols / 2);
            DijkstraResult d;
            BPathResult b;

            double t0 = now_ms();
            dijkstra_solve(&g, target, &d);
            double t1 = now_ms();
            bpath_solve(&g, target, &b);
            double t2 = now_ms();

            d_ms += t1 - t0;
            b_ms += t2 - t1;
            d_found += d.reachable;
            d_impossible += d.reachable && d.verdict == ROUTE_IMPOSSIBLE;
            d_incomplete += d.reachable && d.verdict == ROUTE_INCOMPLETE;
            b_found += b.reachable;
            dijkstra_free(&d);
            bpath_free(&b);
        }
        ui_progress_end();

        /* memory: two adjacency lists vs. a 1-byte molecule x reaction matrix */
        long entries = 0;
        for (int r = 0; r < g.n_rxns; r++) entries += g.rxns[r].n_reactants + 1;
        double adj_kb = (entries * (double)sizeof(ListNode) + 2.0 * g.n_mols * sizeof(List)) / 1024.0;
        double matrix_kb = (double)g.n_mols * g.n_rxns / 1024.0;
        double impossible_pct = d_found ? 100.0 * d_impossible / d_found : 0.0;
        double incomplete_pct = d_found ? 100.0 * d_incomplete / d_found : 0.0;
        double found_pct = 100.0 * b_found / QUERIES;

        printf("%-9d %-9d %-12.3f %-10.3f %-13.1f %-13.1f %-13.1f %-11.0f %.0f\n", g.n_mols,
               g.n_rxns, d_ms / QUERIES, b_ms / QUERIES, impossible_pct, incomplete_pct,
               found_pct, adj_kb, matrix_kb);
        if (csv)
            fprintf(csv, "%d,%d,%.4f,%.4f,%.2f,%.2f,%.2f,%.1f,%.1f\n", g.n_mols, g.n_rxns,
                    d_ms / QUERIES, b_ms / QUERIES, impossible_pct, incomplete_pct,
                    found_pct, adj_kb, matrix_kb);
        graph_free(&g);
    }

    printf("\nBoth Dijkstra columns are %% of the routes it returned, and both are wrong:\n");
    printf("  impossible = uses a reactant that can never be made\n");
    printf("  incomplete = misses the steps that make its own reactants, so its cost is too low\n");
    printf("B-Path returns neither. Dijkstra's time includes checking its route.\n");
    printf("Both searches are O((V + R) log V).\n");
    if (csv) {
        fclose(csv);
        printf("  [saved] %s\n", csv_path);
    }
}
