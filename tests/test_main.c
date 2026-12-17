/* test_main.c - Unit tests for every data structure, the graph, the loader,
 * the three solvers and the T1-T5 scenarios. Exit code 0 = all passed.
 * Run from the project root (it reads data/ and writes to output/). */
#include "../src/bpath.h"
#include "../src/dijkstra.h"
#include "../src/ds/bst.h"
#include "../src/ds/dsu.h"
#include "../src/ds/hashmap.h"
#include "../src/ds/heap.h"
#include "../src/ds/list.h"
#include "../src/ds/queue.h"
#include "../src/ds/stack.h"
#include "../src/ds/trie.h"
#include "../src/ds/vector.h"
#include "../src/graph.h"
#include "../src/loader.h"
#include "../src/pareto.h"
#include "../src/rxntext.h"
#include "../src/scenarios.h"
#include "../src/smiles.h"
#include "../src/strbuf.h"
#include "../src/util.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int run = 0, failed = 0;

#define CHECK(cond)                                              \
    do {                                                         \
        run++;                                                   \
        if (!(cond)) {                                           \
            failed++;                                            \
            printf("  FAIL line %d: %s\n", __LINE__, #cond);     \
        }                                                        \
    } while (0)

static int near(double a, double b) {
    return fabs(a - b) < 1e-6;
}

static void test_vector_stack_queue(void) {
    printf("vector / stack / queue\n");
    IntVec v;
    vec_init(&v);
    for (int i = 0; i < 100; i++) vec_push(&v, i * 2);
    CHECK(v.size == 100 && v.data[50] == 100);
    CHECK(vec_contains(&v, 198) && !vec_contains(&v, 7));
    vec_free(&v);

    Stack s;
    stack_init(&s);
    CHECK(stack_empty(&s));
    for (int i = 1; i <= 3; i++) stack_push(&s, i);
    CHECK(stack_pop(&s) == 3 && stack_pop(&s) == 2 && stack_pop(&s) == 1);
    CHECK(stack_empty(&s));
    stack_free(&s);

    Queue q;
    queue_init(&q);
    for (int i = 0; i < 6; i++) queue_push(&q, i);
    CHECK(queue_pop(&q) == 0 && queue_pop(&q) == 1);
    for (int i = 6; i < 20; i++) queue_push(&q, i);   /* wraps around and grows */
    int ok = 1;
    for (int i = 2; i < 20; i++) ok &= queue_pop(&q) == i;
    CHECK(ok && queue_empty(&q));
    queue_free(&q);
}

static void test_list_heap(void) {
    printf("linked list / min-heap\n");
    List l;
    list_init(&l);
    list_push(&l, 1);
    list_push(&l, 2);
    CHECK(l.size == 2 && l.head->value == 2 && l.head->next->value == 1);
    list_free(&l);
    CHECK(l.head == NULL);

    MinHeap h;
    heap_init(&h);
    double keys[] = {5, 3, 8, 1, 9, 2, 7};
    for (int i = 0; i < 7; i++) heap_push(&h, keys[i], i);
    double last = -1;
    int sorted = 1;
    while (!heap_empty(&h)) {
        HeapItem it = heap_pop(&h);
        sorted &= it.key >= last;
        last = it.key;
    }
    CHECK(sorted);
    heap_free(&h);
}

static void test_hashmap(void) {
    printf("hash map\n");
    HashMap m;
    hashmap_init(&m);
    CHECK(hashmap_get(&m, "CCO") == -1);
    hashmap_put(&m, "CCO", 1);
    hashmap_put(&m, "CCO", 5);   /* update */
    CHECK(hashmap_get(&m, "CCO") == 5 && m.size == 1);

    char key[16];
    for (int i = 0; i < 1000; i++) {   /* forces several rehashes */
        snprintf(key, sizeof(key), "MOL%d", i);
        hashmap_put(&m, key, i);
    }
    CHECK(m.size == 1001 && m.n_buckets > 16);
    CHECK(hashmap_get(&m, "MOL777") == 777);
    hashmap_free(&m);
}

static void test_bst_trie_dsu(void) {
    printf("BST / trie / union-find\n");
    const char *names[] = {"Phenol", "aspirin", "Benzene", "CO2", "Water"};
    BstNode *root = NULL;
    for (int i = 0; i < 5; i++) root = bst_insert(root, names[i], i);
    IntVec order;
    vec_init(&order);
    bst_inorder(root, &order);
    /* alphabetical, ignoring case: aspirin, Benzene, CO2, Phenol, Water */
    CHECK(order.size == 5 && order.data[0] == 1 && order.data[1] == 2 && order.data[4] == 4);
    CHECK(bst_find(root, "PHENOL") == 0 && bst_find(root, "Toluene") == -1);
    vec_free(&order);
    bst_free(root);

    TrieNode *t = trie_create();
    trie_insert(t, "Ibuprofen", 0);
    trie_insert(t, "Ibuprofen_Oxime", 1);
    trie_insert(t, "Isopropanol", 2);
    IntVec found;
    vec_init(&found);
    trie_with_prefix(t, "ibu", &found);
    CHECK(found.size == 2);
    vec_clear(&found);
    trie_with_prefix(t, "x", &found);
    CHECK(found.size == 0);
    CHECK(trie_find(t, "ISOPROPANOL") == 2 && trie_find(t, "Iso") == -1);
    vec_free(&found);
    trie_free(t);

    DSU d;
    dsu_init(&d, 6);
    dsu_unite(&d, 0, 1);
    dsu_unite(&d, 1, 2);
    dsu_unite(&d, 4, 5);
    CHECK(d.n_sets == 3);
    CHECK(dsu_find(&d, 0) == dsu_find(&d, 2) && dsu_find(&d, 0) != dsu_find(&d, 4));
    dsu_free(&d);
}

static void test_graph(void) {
    printf("graph\n");
    Graph g;
    graph_init(&g);
    int a = graph_add_molecule(&g, "A", "C", 1, 1.0, 0.1);
    int b = graph_add_molecule(&g, "B", NULL, 0, 0, 0);
    CHECK(graph_add_molecule(&g, "A", NULL, 1, 1.0, 0.1) == a);   /* no duplicates */
    CHECK(graph_find(&g, "C") == a && graph_find(&g, "B") == b && graph_find(&g, "Z") == -1);

    int r[] = {a};
    CHECK(graph_add_reaction(&g, "A->B", r, 1, b, 2.0, 0.5) == 0);
    CHECK(graph_add_reaction(&g, "bad", r, 0, b, 1.0, 0.0) == -1);
    CHECK(g.uses[a].size == 1 && g.makes[b].size == 1);

    char makeable[2];
    CHECK(graph_makeable(&g, makeable) == 2);
    CHECK(graph_count_families(&g) == 1);
    graph_free(&g);
}

static void test_dataset(void) {
    printf("dataset (data/*.csv)\n");
    Graph g;
    graph_init(&g);
    if (load_network(&g, "data/molecules.csv", "data/reactions.csv") != 0) {
        CHECK(!"could not load data/ - run tests from the project root");
        graph_free(&g);
        return;
    }
    CHECK(g.n_mols == 49 && g.n_rxns == 34);
    CHECK(graph_find(&g, "2,6-Dimethylaniline") >= 0);   /* quoted CSV field */

    DijkstraResult d;
    BPathResult b;
    ParetoResult p;

    int aspirin = graph_find(&g, "Aspirin");
    dijkstra_solve(&g, aspirin, &d);
    bpath_solve(&g, aspirin, &b);
    pareto_solve(&g, aspirin, &p);
    CHECK(d.verdict == ROUTE_IMPOSSIBLE);      /* falls for the R07 trap */
    CHECK(b.reachable && near(b.plan.cost, 6.6));
    CHECK(p.n == 6 && p.routes[0].cost <= p.routes[p.n - 1].cost);
    CHECK(p.routes[0].hazard > p.routes[p.n - 1].hazard);
    dijkstra_free(&d);
    bpath_free(&b);
    pareto_free(&p);

    int api = graph_find(&g, "Convergent_Heterocycle_API");
    bpath_solve(&g, api, &b);
    CHECK(near(b.tree_cost, 36.2) && near(b.plan.cost, 24.3) && b.plan.steps.size == 4);
    /* synthesis order: the final coupling step comes last */
    CHECK(strstr(g.rxns[b.plan.steps.data[3]].name, "R33") != NULL);
    bpath_free(&b);

    int ibu = graph_find(&g, "Ibuprofen");
    pareto_solve(&g, ibu, &p);
    CHECK(p.n == 3);
    pareto_free(&p);

    /* Ibuprofen: every reactant is obtainable, but Dijkstra's single path
     * leaves out the steps that make them, so its cost undercuts the plan. */
    dijkstra_solve(&g, ibu, &d);
    bpath_solve(&g, ibu, &b);
    CHECK(d.verdict == ROUTE_INCOMPLETE);
    CHECK(d.cost < b.plan.cost && d.route.size < b.plan.steps.size);
    dijkstra_free(&d);
    bpath_free(&b);

    int taxol = graph_find(&g, "Unreachable_Taxol_Analog");
    bpath_solve(&g, taxol, &b);
    pareto_solve(&g, taxol, &p);
    CHECK(!b.reachable && p.n == 0);
    bpath_free(&b);
    pareto_free(&p);

    make_dir("output");
    bpath_solve(&g, aspirin, &b);
    export_dot(&g, &b.plan.steps, aspirin, NULL, "output/test_export.dot");
    CHECK(file_exists("output/test_export.dot"));
    remove("output/test_export.dot");
    bpath_free(&b);

    graph_free(&g);
}

static void test_strbuf_smiles(void) {
    printf("string buffer / SMILES checker\n");
    StrBuf sb;
    sb_init(&sb);
    for (int i = 0; i < 500; i++) sb_addf(&sb, "%d,", i);   /* forces growth */
    CHECK(sb.len > 1000 && sb.data[sb.len] == '\0');
    sb_free(&sb);

    sb_init(&sb);
    sb_add(&sb, "ab");
    sb_addf(&sb, "-%d-%s", 42, "x");
    CHECK(strcmp(sb.data, "ab-42-x") == 0 && sb.len == 7);
    sb_free(&sb);

    CHECK(smiles_check("CC(=O)Oc1ccccc1C(=O)O").ok);
    CHECK(smiles_check("c1ccccc1").ok);
    CHECK(smiles_check("[NH4+]").ok);
    CHECK(smiles_check("C[C@H](N)C(=O)O").ok);
    CHECK(!smiles_check("CC(=O").ok);            /* unclosed bracket */
    CHECK(!smiles_check("CC)=O(").ok);           /* wrong order */
    CHECK(!smiles_check("c1ccccc").ok);          /* unclosed ring */
    CHECK(!smiles_check("").ok);
    CHECK(smiles_check("CC(=O)O").atoms == 4);

    CHECK(smiles_looks_like("CC(=O)O") && smiles_looks_like("c1ccccc1"));
    CHECK(smiles_looks_like("[H][H]") && smiles_looks_like("CC(=O)[O-].[Na+]"));
    CHECK(!smiles_looks_like("Acetic_Anhydride") && !smiles_looks_like("2,6-Dimethyl"));
    /* chemical names use the same brackets and hyphens as SMILES */
    CHECK(!smiles_looks_like("1-(4-Isobutylphenyl)ethanol"));
    CHECK(!smiles_looks_like("4-Hydroxyacetophenone"));
    CHECK(!smiles_looks_like("Nitrobenzene") && !smiles_looks_like("Ketene"));
}

static void test_rxntext(void) {
    printf("reaction text parser\n");
    Graph g;
    graph_init(&g);
    ParseNotes notes;
    notes_init(&notes);

    const char *text =
        "# a comment\n"
        "mol Ethanol CCO\n"
        "buy Ethanol 0.9 1.2\n"
        "buy CC(=O)O 1.0 1.8\n"
        "Fischer: CC(=O)O + Ethanol -> CC(=O)OCC @ 2.0 3.0\n"
        "CC(=O)O + CCO >> CC(=O)OCC\n"              /* ">>" arrow, defaults */
        "this line has no arrow\n";
    int added = rxntext_parse(&g, text, &notes);

    CHECK(added == 2);
    CHECK(notes_error_count(&notes) == 1);        /* only the arrow-less line */
    CHECK(graph_find(&g, "Ethanol") == graph_find(&g, "CCO"));   /* mol alias */
    CHECK(graph_find(&g, "Ethanol") >= 0 && g.mols[graph_find(&g, "Ethanol")].purchasable);
    CHECK(g.n_mols == 3);                         /* ethanol, acid, ester */

    int ester = graph_find(&g, "CC(=O)OCC");
    CHECK(ester >= 0);
    CHECK(near(g.rxns[0].cost, 2.0) && near(g.rxns[0].hazard, 3.0));
    CHECK(near(g.rxns[1].cost, 1.0) && near(g.rxns[1].hazard, 1.0));   /* defaults */
    CHECK(strcmp(g.rxns[0].name, "Fischer") == 0);

    BPathResult b;
    bpath_solve(&g, ester, &b);
    CHECK(b.reachable && near(b.plan.cost, 2.9));   /* 1.0 + 0.9 + 1.0 cheapest rxn */
    bpath_free(&b);

    notes_free(&notes);
    graph_free(&g);
}

/* '+' and '@' inside brackets belong to the SMILES, not to the syntax. */
static void test_rxntext_brackets(void) {
    printf("parser keeps SMILES brackets intact\n");
    Graph g;
    graph_init(&g);
    ParseNotes notes;
    notes_init(&notes);

    rxntext_parse(&g, "buy [NH4+] 1.0 0.5\n"
                      "buy C[C@H](N)C 2.0 0.5\n"
                      "[NH4+] + C[C@H](N)C -> Product @ 1.0 1.0\n", &notes);

    CHECK(notes_error_count(&notes) == 0);
    CHECK(g.n_mols == 3 && g.n_rxns == 1);
    CHECK(graph_find(&g, "[NH4+]") >= 0);
    CHECK(graph_find(&g, "C[C@H](N)C") >= 0);
    CHECK(g.rxns[0].n_reactants == 2);

    notes_free(&notes);
    graph_free(&g);
}

/* Writing the dataset out as text and reading it back must lose nothing. */
static void test_rxntext_roundtrip(void) {
    printf("text round-trip keeps names and SMILES\n");
    Graph original;
    graph_init(&original);
    if (load_network(&original, "data/molecules.csv", "data/reactions.csv") != 0) {
        CHECK(!"could not load data/");
        graph_free(&original);
        return;
    }

    StrBuf text;
    sb_init(&text);
    rxntext_format(&original, &text);

    Graph copy;
    graph_init(&copy);
    ParseNotes notes;
    notes_init(&notes);
    rxntext_parse(&copy, text.data, &notes);

    CHECK(notes.n == 0);        /* not even a warning on the real dataset */
    CHECK(copy.n_mols == original.n_mols);
    CHECK(copy.n_rxns == original.n_rxns);
    CHECK(copy.index.size == original.index.size);       /* SMILES survived */
    CHECK(graph_find(&copy, "CC(=O)Oc1ccccc1C(=O)O") == graph_find(&copy, "Aspirin"));

    /* and it still gives the same answer */
    BPathResult a, b;
    bpath_solve(&original, graph_find(&original, "Aspirin"), &a);
    bpath_solve(&copy, graph_find(&copy, "Aspirin"), &b);
    CHECK(a.reachable && b.reachable && near(a.plan.cost, b.plan.cost));
    bpath_free(&a);
    bpath_free(&b);

    notes_free(&notes);
    sb_free(&text);
    graph_free(&copy);
    graph_free(&original);
}

static void test_scenarios(void) {
    printf("scenarios T1-T5\n");
    for (int id = 1; id <= N_SCENARIOS; id++) CHECK(scenario_run(id, 0));
}

int main(void) {
    test_vector_stack_queue();
    test_list_heap();
    test_hashmap();
    test_bst_trie_dsu();
    test_graph();
    test_strbuf_smiles();
    test_rxntext();
    test_rxntext_brackets();
    test_rxntext_roundtrip();
    test_dataset();
    test_scenarios();
    printf("\n%d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
