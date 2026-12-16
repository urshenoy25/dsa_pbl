/**
 * @file run_tests.c
 * @brief Automated unit & boundary-case test suite.
 *
 * Tests:
 *   Unit tests for hash_map (insert, lookup, collision, resize)
 *   Unit tests for min_heap (insert, extract-min, decrease-key)
 *   Unit tests for hypergraph (add vertex/edge, adjacency list build)
 *   Scenario tests T1–T5 with pass/fail assertions
 *
 * Build: make test
 * Run:   ./retrosyn_test
 * Expected output: all tests PASS with zero assertion failures.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <assert.h>

#include "../include/hash_map.h"
#include "../include/min_heap.h"
#include "../include/hypergraph.h"
#include "../include/dijkstra_flat.h"
#include "../include/bpath_solver.h"
#include "../include/pareto_solver.h"
#include "../include/csv_loader.h"

/* ── Test counters ───────────────────────────────────────────────────────── */
static int tests_run  = 0;
static int tests_pass = 0;
static int tests_fail = 0;

#define TEST(name, expr)                                       \
    do {                                                       \
        tests_run++;                                           \
        if (expr) {                                            \
            printf("  [PASS] %s\n", name);                    \
            tests_pass++;                                      \
        } else {                                               \
            printf("  [FAIL] %s  (line %d)\n", name, __LINE__); \
            tests_fail++;                                      \
        }                                                      \
    } while (0)

/* ═══════════════════════════════════════════════════════════════════════════
 * HashMap Tests
 * ══════════════════════════════════════════════════════════════════════════ */
static void test_hash_map(void) {
    printf("\n── HashMap Unit Tests ──\n");
    HashMap *map = hash_map_create();
    TEST("create non-null", map != NULL);
    TEST("get from empty returns -1", hash_map_get(map, "CC") == -1);

    hash_map_put(map, "CC", 0);
    hash_map_put(map, "CCO", 1);
    hash_map_put(map, "c1ccccc1", 2);

    TEST("get CC returns 0",       hash_map_get(map, "CC")       == 0);
    TEST("get CCO returns 1",      hash_map_get(map, "CCO")      == 1);
    TEST("get c1ccccc1 returns 2", hash_map_get(map, "c1ccccc1") == 2);
    TEST("get unknown returns -1", hash_map_get(map, "CCOOH")    == -1);
    TEST("size equals 3",          hash_map_size(map) == 3);

    /* Update */
    hash_map_put(map, "CC", 99);
    TEST("update CC to 99", hash_map_get(map, "CC") == 99);

    /* Collision stress: insert 50 entries to force resize */
    char key[16];
    for (int i = 10; i < 60; i++) {
        snprintf(key, sizeof(key), "MOL%d", i);
        hash_map_put(map, key, i);
    }
    TEST("size after 50 more inserts = 53", hash_map_size(map) == 53);
    snprintf(key, sizeof(key), "MOL42");
    TEST("lookup after resize: MOL42 == 42", hash_map_get(map, "MOL42") == 42);

    hash_map_destroy(map);
    TEST("destroy without crash", 1);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * MinHeap Tests
 * ══════════════════════════════════════════════════════════════════════════ */
static void test_min_heap(void) {
    printf("\n── MinHeap Unit Tests ──\n");
    MinHeap *h = min_heap_create(10);
    TEST("create non-null", h != NULL);
    TEST("empty on creation", min_heap_empty(h));

    min_heap_insert(h, 3, 5.0, 0.0);
    min_heap_insert(h, 1, 2.0, 0.0);
    min_heap_insert(h, 7, 8.0, 0.0);
    min_heap_insert(h, 0, 1.0, 0.0);

    TEST("not empty after inserts", !min_heap_empty(h));
    TEST("contains vertex 3", min_heap_contains(h, 3));
    TEST("does not contain vertex 5", !min_heap_contains(h, 5));

    HeapNode out;
    min_heap_extract_min(h, &out);
    TEST("extract_min gives vertex 0 (cost 1.0)", out.vertex == 0 && fabs(out.cost - 1.0) < 1e-9);

    min_heap_extract_min(h, &out);
    TEST("second extract gives vertex 1 (cost 2.0)", out.vertex == 1 && fabs(out.cost - 2.0) < 1e-9);

    /* decrease-key: reduce cost of vertex 7 from 8.0 to 0.5 */
    min_heap_decrease_key(h, 7, 0.5, 0.0);
    min_heap_extract_min(h, &out);
    TEST("after decrease_key, vertex 7 extracted first (cost 0.5)",
         out.vertex == 7 && fabs(out.cost - 0.5) < 1e-9);

    min_heap_destroy(h);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Hypergraph Tests
 * ══════════════════════════════════════════════════════════════════════════ */
static void test_hypergraph(void) {
    printf("\n── Hypergraph Unit Tests ──\n");
    Hypergraph *hg = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    TEST("hypergraph alloc non-null", hg != NULL);
    if (!hg) return;
    hypergraph_init(hg);

    int A = hypergraph_add_vertex(hg, "A", 1, 1.0, 0.1);
    int B = hypergraph_add_vertex(hg, "B", 1, 2.0, 0.2);
    int C = hypergraph_add_vertex(hg, "C", 0, 0.0, 0.0);

    TEST("vertex A id == 0", A == 0);
    TEST("vertex B id == 1", B == 1);
    TEST("n_vertices == 3",  hg->n_vertices == 3);

    int r[] = {A, B};
    int eid = hypergraph_add_edge(hg, r, 2, C, 3.0, 0.5, "A+B->C");
    TEST("edge eid == 0",      eid == 0);
    TEST("n_edges == 1",       hg->n_edges == 1);
    TEST("edge product == C",  hg->edges[0].product == C);
    TEST("edge n_reactants==2",hg->edges[0].n_reactants == 2);

    hypergraph_build_adjacency(hg);

    /* Forward star: A should point to edge 0 */
    TEST("fwd_start[A]==0", hg->fwd_start[A] == 0);
    TEST("fwd_adj[fwd_start[A]]==0", hg->fwd_adj[hg->fwd_start[A]] == 0);
    /* B should also point to edge 0 */
    TEST("fwd_adj for B points to edge 0",
         hg->fwd_adj[hg->fwd_start[B]] == 0);
    /* Backward star: C should point to edge 0 */
    TEST("bwd_adj[C] points to edge 0",
         hg->bwd_adj[hg->bwd_start[C]] == 0);

    free(hg);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * Scenario Tests (match main.c scenarios)
 * ══════════════════════════════════════════════════════════════════════════ */
static void test_T1_dijkstra_trap(void) {
    printf("\n── T1: Dijkstra Trap Scenario Test ──\n");
    Hypergraph     *hg   = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    DijkstraResult *dres = (DijkstraResult *)calloc(1, sizeof(DijkstraResult));
    BPathResult    *bres = (BPathResult *)calloc(1, sizeof(BPathResult));
    if (!hg || !dres || !bres) { free(hg); free(dres); free(bres); return; }
    hypergraph_init(hg);

    int A = hypergraph_add_vertex(hg, "A", 1, 1.0, 0.5);
    int X = hypergraph_add_vertex(hg, "X", 0, 0.0, 0.0);
    int B = hypergraph_add_vertex(hg, "B", 1, 1.5, 0.3);
    int T = hypergraph_add_vertex(hg, "T", 0, 0.0, 0.0);
    int r1[] = {A, X}; hypergraph_add_edge(hg, r1, 2, T, 2.0, 1.0, "R1");
    int r2[] = {A, B}; hypergraph_add_edge(hg, r2, 2, T, 10.0, 0.4, "R2");
    hypergraph_build_adjacency(hg);

    dijkstra_flat_solve(hg, T, dres);
    bpath_solve(hg, T, bres);

    TEST("T1: Dijkstra reports reachable",    dres->reachable == 1);
    TEST("T1: Dijkstra route is INVALID",     dres->valid     == 0);
    TEST("T1: BPath finds VALID route",       bres->reachable == 1);
    /* B-Path should pick R2 (cost = A(1) + B(1.5) + R2(10) = 12.5) */
    TEST("T1: BPath cost correct (~12.5)",    fabs(bres->best_cost[T] - 12.5) < 0.01);

    free(hg); free(dres); free(bres);
}

static void test_T2_cycle_guard(void) {
    printf("\n── T2: Reversible Equilibrium Cycle Guard Test ──\n");
    Hypergraph  *hg   = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    BPathResult *bres = (BPathResult *)calloc(1, sizeof(BPathResult));
    if (!hg || !bres) { free(hg); free(bres); return; }
    hypergraph_init(hg);

    int A = hypergraph_add_vertex(hg, "A", 1, 1.0, 0.2);
    int B = hypergraph_add_vertex(hg, "B", 0, 0.0, 0.0);
    int T = hypergraph_add_vertex(hg, "T", 0, 0.0, 0.0);
    int ra[] = {A}; hypergraph_add_edge(hg, ra, 1, B, 2.0, 0.3, "A->B");
    int rb[] = {B}; hypergraph_add_edge(hg, rb, 1, A, 1.0, 0.1, "B->A");
    int rt[] = {B}; hypergraph_add_edge(hg, rt, 1, T, 5.0, 0.6, "B->T");
    hypergraph_build_adjacency(hg);

    bpath_solve(hg, T, bres);
    /* Cost: A(1) + A->B(2) + B->T(5) = 8 */
    TEST("T2: B-Path terminates and finds route", bres->reachable == 1);
    TEST("T2: Correct cost (8.0)",                fabs(bres->best_cost[T] - 8.0) < 0.01);

    free(hg); free(bres);
}

static void test_T3_unreachable(void) {
    printf("\n── T3: Unreachable Target Test ──\n");
    Hypergraph     *hg   = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    DijkstraResult *dres = (DijkstraResult *)calloc(1, sizeof(DijkstraResult));
    BPathResult    *bres = (BPathResult *)calloc(1, sizeof(BPathResult));
    if (!hg || !dres || !bres) { free(hg); free(dres); free(bres); return; }
    hypergraph_init(hg);

    int A = hypergraph_add_vertex(hg, "A", 1, 1.0, 0.1);
    int B = hypergraph_add_vertex(hg, "B", 1, 2.0, 0.2);
    int C = hypergraph_add_vertex(hg, "C", 0, 0.0, 0.0);
    int T = hypergraph_add_vertex(hg, "T", 0, 0.0, 0.0); /* Isolated */
    int r1[] = {A, B}; hypergraph_add_edge(hg, r1, 2, C, 3.0, 0.5, "A+B->C");
    hypergraph_build_adjacency(hg);

    dijkstra_flat_solve(hg, T, dres);
    bpath_solve(hg, T, bres);

    TEST("T3: Dijkstra reports unreachable", dres->reachable == 0);
    TEST("T3: BPath reports unreachable",    bres->reachable == 0);

    free(hg); free(dres); free(bres);
}

static void test_T4_partial_and(void) {
    printf("\n── T4: Partial AND-Node Test ──\n");
    Hypergraph     *hg   = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    DijkstraResult *dres = (DijkstraResult *)calloc(1, sizeof(DijkstraResult));
    BPathResult    *bres = (BPathResult *)calloc(1, sizeof(BPathResult));
    if (!hg || !dres || !bres) { free(hg); free(dres); free(bres); return; }
    hypergraph_init(hg);

    int A = hypergraph_add_vertex(hg, "A", 1, 1.0, 0.2);
    int U = hypergraph_add_vertex(hg, "U", 0, 0.0, 0.0); /* Unavailable */
    int T = hypergraph_add_vertex(hg, "T", 0, 0.0, 0.0);
    int r1[] = {A, U}; hypergraph_add_edge(hg, r1, 2, T, 3.0, 0.4, "{A,U}->T");
    hypergraph_build_adjacency(hg);

    dijkstra_flat_solve(hg, T, dres);
    bpath_solve(hg, T, bres);

    /* Dijkstra: reaches T via A (flattened), but invalid (U missing) */
    TEST("T4: Dijkstra invalid (U missing)", dres->valid == 0);
    /* B-Path: unreached_count[e] stays 1 (U never finalized) */
    TEST("T4: BPath blocked (T unreachable)", bres->reachable == 0);

    free(hg); free(dres); free(bres);
}

static void test_T5_convergent(void) {
    printf("\n── T5: Convergent Route Deduplication Test ──\n");
    Hypergraph  *hg   = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    BPathResult *bres = (BPathResult *)calloc(1, sizeof(BPathResult));
    if (!hg || !bres) { free(hg); free(bres); return; }
    hypergraph_init(hg);

    int M  = hypergraph_add_vertex(hg, "M",  1, 5.0, 1.0);
    int P1 = hypergraph_add_vertex(hg, "P1", 0, 0.0, 0.0);
    int P2 = hypergraph_add_vertex(hg, "P2", 0, 0.0, 0.0);
    int T  = hypergraph_add_vertex(hg, "T",  0, 0.0, 0.0);
    int rm1[]  = {M};      hypergraph_add_edge(hg, rm1,  1, P1, 1.0, 0.3, "M->P1");
    int rm2[]  = {M};      hypergraph_add_edge(hg, rm2,  1, P2, 1.0, 0.3, "M->P2");
    int rcon[] = {P1, P2}; hypergraph_add_edge(hg, rcon, 2, T,  2.0, 0.5, "{P1,P2}->T");
    hypergraph_build_adjacency(hg);

    bpath_solve(hg, T, bres);
    /*
     * Additive tree cost:
     *   best_cost[M]  = 5.0
     *   best_cost[P1] = 6.0, best_cost[P2] = 6.0
     *   best_cost[T]  = 6.0 + 6.0 + 2.0 = 14.0
     * True convergent DAG cost:
     *   M (5.0) + R_MP1 (1.0) + R_MP2 (1.0) + R_T (2.0) = 9.0
     */
    TEST("T5: BPath finds route",          bres->reachable == 1);
    TEST("T5: Additive tree cost == 14.0", fabs(bres->best_cost[T] - 14.0) < 0.01);
    TEST("T5: True DAG cost == 9.0",       fabs(bres->dag_cost - 9.0) < 0.01);
    /* Verify DAG has exactly 3 reactions */
    TEST("T5: DAG has 3 reactions",        bres->dag_size == 3);

    free(hg); free(bres);
}

static void test_pareto_dominance(void) {
    printf("\n── Pareto Dominance Tests ──\n");
    ParetoLabel L1 = {3.0, 1.0, 0, 1, "R1", {0}};
    ParetoLabel L2 = {5.0, 2.0, 0, 1, "R2", {0}};
    ParetoLabel L3 = {3.0, 2.0, 0, 1, "R3", {0}};
    ParetoLabel L4 = {2.0, 3.0, 0, 1, "R4", {0}};
    ParetoLabel L1_dup = {3.0 + 1e-8, 1.0 - 1e-8, 1, 1, "R1_dup", {0}};

    TEST("L1 dominates L2",        pareto_dominates(&L1, &L2) == 1);
    TEST("L1 dominates L3",        pareto_dominates(&L1, &L3) == 1);
    TEST("L2 does not dominate L1",pareto_dominates(&L2, &L1) == 0);
    TEST("L1 does not dom L4",     pareto_dominates(&L1, &L4) == 0);
    TEST("L4 does not dom L1",     pareto_dominates(&L4, &L1) == 0);

    ParetoFront front = {0};
    pareto_front_add(&front, &L1);
    pareto_front_add(&front, &L4);
    /* L2 is dominated by L1 — should not be inserted */
    int added = pareto_front_add(&front, &L2);
    TEST("Dominated label rejected from front", added == 0);
    int dup_added = pareto_front_add(&front, &L1_dup);
    TEST("Duplicate (cost, hazard) rejected from front", dup_added == 0);
}

static void test_csv_loader(void) {
    printf("\n── CSV Loader + HashMap Integration Tests ──\n");
    Hypergraph     *hg   = (Hypergraph *)calloc(1, sizeof(Hypergraph));
    DijkstraResult *dres = (DijkstraResult *)calloc(1, sizeof(DijkstraResult));
    BPathResult    *bres = (BPathResult *)calloc(1, sizeof(BPathResult));
    ParetoResult   *pres = (ParetoResult *)calloc(1, sizeof(ParetoResult));
    HashMap        *map  = hash_map_create();

    TEST("CSV test allocations succeeded", hg && dres && bres && pres && map);
    if (!hg || !dres || !bres || !pres || !map) {
        free(hg); free(dres); free(bres); free(pres);
        hash_map_destroy(map);
        return;
    }

    int rc = csv_load_network("data/molecules.csv", "data/reactions.csv", hg, map);
    TEST("csv_load_network succeeds", rc == 0);
    TEST("49 molecules loaded", hg->n_vertices == 49);
    TEST("34 reactions loaded", hg->n_edges == 34);

    /* Both SMILES and quoted/unquoted names resolve to same vertex ID */
    int asp_by_name   = hash_map_get(map, "Aspirin");
    int asp_by_smiles = hash_map_get(map, "CC(=O)Oc1ccccc1C(=O)O");
    TEST("Aspirin resolves by name and SMILES to same ID",
         asp_by_name >= 0 && asp_by_name == asp_by_smiles);

    int dma_by_name   = hash_map_get(map, "2,6-Dimethylaniline");
    int dma_by_smiles = hash_map_get(map, "Cc1cccc(C)c1N");
    TEST("Quoted CSV name 2,6-Dimethylaniline resolves",
         dma_by_name >= 0 && dma_by_name == dma_by_smiles);

    /* Aspirin: Dijkstra trapped by R07, B-Path finds valid route, Pareto finds front + dominated */
    dijkstra_flat_solve(hg, asp_by_name, dres);
    bpath_solve(hg, asp_by_name, bres);
    pareto_solve(hg, asp_by_name, pres);
    TEST("Aspirin: Dijkstra trapped (invalid)", dres->reachable == 1 && dres->valid == 0);
    TEST("Aspirin: B-Path valid", bres->reachable == 1);
    TEST("Aspirin: Pareto front non-empty", pres->n_pareto >= 2);
    TEST("Aspirin: Dominated candidates logged", pres->n_dominated > 0);
    TEST("Aspirin: Pareto labels include last_rxn", pres->target_front[0].last_rxn[0] != '\0');

    /* Convergent_Heterocycle_API: True DAG cost < Additive tree cost; deduplicated Pareto */
    int conv_id = hash_map_get(map, "Convergent_Heterocycle_API");
    TEST("Convergent_Heterocycle_API resolved", conv_id >= 0);
    bpath_solve(hg, conv_id, bres);
    pareto_solve(hg, conv_id, pres);
    TEST("Convergent_Heterocycle_API reachable", bres->reachable == 1);
    TEST("Convergent_Heterocycle_API tree cost == 36.2",
         fabs(bres->best_cost[conv_id] - 36.2) < 0.01);
    TEST("Convergent_Heterocycle_API true DAG cost == 24.3",
         fabs(bres->dag_cost - 24.3) < 0.01);
    TEST("Convergent_Heterocycle_API Pareto deduplicated to 1 unique route",
         pres->n_pareto == 1);

    /* Paracetamol & Ibuprofen reachable; reversible R16/R17 terminates cleanly */
    int para_id = hash_map_get(map, "Paracetamol");
    bpath_solve(hg, para_id, bres);
    pareto_solve(hg, para_id, pres);
    TEST("Paracetamol reachable", para_id >= 0 && bres->reachable == 1);
    TEST("Paracetamol Pareto front deduplicated (< 10)", pres->n_pareto >= 1 && pres->n_pareto < 10);

    int ibu_id = hash_map_get(map, "Ibuprofen");
    bpath_solve(hg, ibu_id, bres);
    pareto_solve(hg, ibu_id, pres);
    TEST("Ibuprofen reachable", ibu_id >= 0 && bres->reachable == 1);
    TEST("Ibuprofen Pareto front has 3 routes", pres->n_pareto == 3);

    int cheap_idx = 0, green_idx = 0;
    for (int i = 1; i < pres->target_front_size; i++) {
        if (pres->target_front[i].cost < pres->target_front[cheap_idx].cost) cheap_idx = i;
        if (pres->target_front[i].hazard < pres->target_front[green_idx].hazard) green_idx = i;
    }
    pareto_export_route_dot(hg, pres, cheap_idx, "/tmp/test_ibu_boots.dot");
    pareto_export_route_dot(hg, pres, green_idx, "/tmp/test_ibu_bhc.dot");
    FILE *fb = fopen("/tmp/test_ibu_boots.dot", "r");
    FILE *fg = fopen("/tmp/test_ibu_bhc.dot", "r");
    TEST("pareto_export_route_dot writes Boots and BHC DOTs", fb != NULL && fg != NULL);
    if (fb) fclose(fb);
    if (fg) fclose(fg);
    remove("/tmp/test_ibu_boots.dot");
    remove("/tmp/test_ibu_bhc.dot");

    /* Unreachable_Taxol_Analog unreachable */
    int tax_id = hash_map_get(map, "Unreachable_Taxol_Analog");
    bpath_solve(hg, tax_id, bres);
    TEST("Unreachable_Taxol_Analog unreachable", tax_id >= 0 && bres->reachable == 0);

    free(hg); free(dres); free(bres); free(pres);
    hash_map_destroy(map);
}

/* ═══════════════════════════════════════════════════════════════════════════
 * MAIN TEST RUNNER
 * ══════════════════════════════════════════════════════════════════════════ */
int main(void) {
    printf("╔═══════════════════════════════════════════════╗\n");
    printf("║  Retrosynthesis Optimizer — Test Suite        ║\n");
    printf("╚═══════════════════════════════════════════════╝\n");

    test_hash_map();
    test_min_heap();
    test_hypergraph();
    test_T1_dijkstra_trap();
    test_T2_cycle_guard();
    test_T3_unreachable();
    test_T4_partial_and();
    test_T5_convergent();
    test_pareto_dominance();
    test_csv_loader();

    printf("\n╔═══════════════════════════════════════════════╗\n");
    printf("║  Results: %3d run | %3d PASS | %3d FAIL       ║\n",
           tests_run, tests_pass, tests_fail);
    printf("╚═══════════════════════════════════════════════╝\n");

    return tests_fail == 0 ? 0 : 1;
}
