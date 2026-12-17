/* main.c - Retrosynthesis Pathway Optimizer: command line + menu.
 *
 *   retrosyn                    the interactive menu (the normal way)
 *   retrosyn --query Aspirin    plan one target and print the result
 *   retrosyn --scenarios        run T1..T5
 *   retrosyn --benchmark        run the scaling benchmark
 *   retrosyn --demo             run everything
 *   retrosyn --data DIR         read molecules.csv / reactions.csv from DIR
 */
#include "benchmark.h"
#include "bpath.h"
#include "dijkstra.h"
#include "ds/bst.h"
#include "ds/trie.h"
#include "graph.h"
#include "loader.h"
#include "pareto.h"
#include "rxntext.h"
#include "scenarios.h"
#include "ui.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OUT_DIR "output"

/* Find the data folder whether we run from the project root or a build folder. */
static const char *find_data_dir(const char *preferred) {
    static const char *candidates[] = {"data", "../data", "../../data"};
    if (preferred) return preferred;
    for (int i = 0; i < 3; i++) {
        char path[256];
        snprintf(path, sizeof(path), "%s/molecules.csv", candidates[i]);
        if (file_exists(path)) return candidates[i];
    }
    return "data";
}

static int load_from_dir(Graph *g, const char *dir) {
    char mol_path[256], rxn_path[256];
    snprintf(mol_path, sizeof(mol_path), "%s/molecules.csv", dir);
    snprintf(rxn_path, sizeof(rxn_path), "%s/reactions.csv", dir);
    if (load_network(g, mol_path, rxn_path) != 0) {
        fprintf(stderr, "Could not load the network from '%s'. Use --data DIR.\n", dir);
        return -1;
    }
    return 0;
}

/* Keep letters, digits and '-' so the name is a safe file name. */
static void safe_filename(const char *src, char *dst, size_t size) {
    size_t i = 0;
    for (; src[i] && i + 1 < size; i++)
        dst[i] = (isalnum((unsigned char)src[i]) || src[i] == '-') ? src[i] : '_';
    dst[i] = '\0';
}

/* Resolve a target by name, SMILES, or name ignoring case. */
static int find_target(const Graph *g, const char *name) {
    int id = graph_find(g, name);
    for (int m = 0; id < 0 && m < g->n_mols; m++)
        if (compare_ignore_case(g->mols[m].name, name) == 0) id = m;
    return id;
}

/* Suggest molecules starting with the same few letters. */
static void suggest(const Graph *g, const char *name) {
    TrieNode *trie = trie_create();
    for (int m = 0; m < g->n_mols; m++) trie_insert(trie, g->mols[m].name, m);

    char prefix[8];
    copy_str(prefix, name, sizeof(prefix));
    IntVec hits;
    vec_init(&hits);
    while (prefix[0] && hits.size == 0) {
        trie_with_prefix(trie, prefix, &hits);
        if (hits.size == 0) prefix[strlen(prefix) - 1] = '\0';
    }

    if (hits.size > 0) {
        printf("  %sDid you mean:%s", UI_GREY, UI_RESET);
        for (int i = 0; i < hits.size && i < 5; i++)
            printf(" %s%s%s", UI_CYAN, g->mols[hits.data[i]].name, UI_RESET);
        printf("\n");
    }
    vec_free(&hits);
    trie_free(trie);
}

/* Run all three solvers on one target and show everything. */
static void plan_target(const Graph *g, const char *name) {
    int target = find_target(g, name);
    if (target < 0) {
        ui_error("No molecule called '%s' in this network.", name);
        suggest(g, name);
        return;
    }

    ui_rule(g->mols[target].name);
    if (strcmp(g->mols[target].name, g->mols[target].smiles) != 0)
        ui_note("%s", g->mols[target].smiles);

    DijkstraResult d;
    BPathResult b;
    ParetoResult p;

    ui_spin("searching");
    dijkstra_solve(g, target, &d);
    ui_spin_tick();
    bpath_solve(g, target, &b);
    ui_spin_tick();
    pareto_solve(g, target, &p);
    ui_spin_end("three solvers finished");

    dijkstra_print(g, &d);
    bpath_print(g, &b);
    pareto_print(g, &p);

    /* Even a runnable Dijkstra route is priced wrong when a reaction has
     * more than one reactant: it pays for one and ignores the rest. */
    if (d.verdict == ROUTE_EXECUTABLE && b.reachable && d.cost < b.plan.cost - 1e-9) {
        printf("\n");
        ui_note("Dijkstra's route is runnable but its %.2f is wrong: the same"
                " chemistry costs %.2f.", d.cost, b.plan.cost);
        ui_note("It charges for one reactant per reaction and ignores the others.");
    }

    char base[NAME_LEN], path[160];
    safe_filename(g->mols[target].name, base, sizeof(base));
    printf("\n");
    if (d.reachable) {
        snprintf(path, sizeof(path), OUT_DIR "/%s_dijkstra.dot", base);
        export_dot(g, &d.route, target, d.makeable, path);
    }
    if (b.reachable) {
        snprintf(path, sizeof(path), OUT_DIR "/%s_bpath.dot", base);
        export_dot(g, &b.plan.steps, target, NULL, path);
    }
    if (p.n > 0) {
        snprintf(path, sizeof(path), OUT_DIR "/%s_pareto.csv", base);
        pareto_export_csv(g, &p, path);
    }

    dijkstra_free(&d);
    bpath_free(&b);
    pareto_free(&p);
}

static void list_molecules(const Graph *g) {
    BstNode *root = NULL;
    for (int m = 0; m < g->n_mols; m++) root = bst_insert(root, g->mols[m].name, m);

    IntVec sorted;
    vec_init(&sorted);
    bst_inorder(root, &sorted);

    char *makeable = xmalloc(g->n_mols > 0 ? (size_t)g->n_mols : 1);
    graph_makeable(g, makeable);

    ui_rule("All molecules, alphabetical (in-order walk of a BST)");
    printf("  %s%-38s %-5s %8s %8s  %s%s\n", UI_GREY, "Name", "Buy", "Cost",
           "Hazard", "Makeable", UI_RESET);
    for (int i = 0; i < sorted.size; i++) {
        const Molecule *m = &g->mols[sorted.data[i]];
        printf("  %-38.38s %-5s ", m->name, m->purchasable ? "yes" : "-");
        if (m->purchasable) printf("%8.2f %8.2f", m->cost, m->hazard);
        else printf("%8s %8s", "-", "-");
        int ok = makeable[sorted.data[i]];
        printf("  %s%s%s\n", ok ? UI_GREEN : UI_RED, ok ? "yes" : "no", UI_RESET);
    }
    ui_note("%d molecules, BST height %d (a perfectly balanced tree would be %d)",
            sorted.size, bst_height(root), 6);

    free(makeable);
    vec_free(&sorted);
    bst_free(root);
}

static void search_prefix(const Graph *g, const char *prefix) {
    TrieNode *trie = trie_create();
    for (int m = 0; m < g->n_mols; m++) trie_insert(trie, g->mols[m].name, m);

    IntVec found;
    vec_init(&found);
    trie_with_prefix(trie, prefix, &found);

    ui_rule("Prefix search (Trie)");
    if (found.size == 0) {
        ui_note("Nothing starts with '%s'.", prefix);
    } else {
        for (int i = 0; i < found.size; i++) {
            const Molecule *m = &g->mols[found.data[i]];
            printf("  %s%s%s%s\n", UI_CYAN, m->name, UI_RESET,
                   m->purchasable ? "  (can be bought)" : "");
        }
        ui_note("%d match%s, found in time proportional to the length of '%s'"
                " - not to the size of the network.",
                found.size, found.size == 1 ? "" : "es", prefix);
    }

    vec_free(&found);
    trie_free(trie);
}

/* Report what the parser made of the text the user typed. */
static void show_notes(const ParseNotes *notes) {
    for (int i = 0; i < notes->n; i++) {
        const ParseNote *n = &notes->items[i];
        printf("  %s%s line %d:%s %s\n", n->warning ? UI_YELLOW : UI_RED,
               n->warning ? "warning" : "error", n->line, UI_RESET, n->message);
    }
}

/* Type a reaction network by hand and solve it. */
static void write_your_own(const Graph *dataset) {
    ui_rule("Write your own reactions");
    printf("  %sOne reaction per line. Finish with a single dot on its own line.%s\n\n",
           UI_GREY, UI_RESET);
    printf("    %sbuy Phenol 1.8 4.0%s        something you can purchase: cost, hazard\n",
           UI_CYAN, UI_RESET);
    printf("    %sA + B -> C @ 2.0 1.5%s      a reaction: cost, hazard\n", UI_CYAN, UI_RESET);
    printf("    %sName: A + B -> C%s          an optional label\n", UI_CYAN, UI_RESET);
    printf("    %sCC(=O)O + CCO -> CC(=O)OCC%s   SMILES works too\n\n", UI_CYAN, UI_RESET);
    ui_note("Anything the parser has not seen becomes a new intermediate.");

    char answer[16];
    ui_prompt("\n  Start from the loaded dataset? [y/N] ", answer, sizeof(answer));
    int keep = (answer[0] == 'y' || answer[0] == 'Y');

    StrBuf text;
    sb_init(&text);
    if (keep) rxntext_format(dataset, &text);

    printf("\n");
    char line[512];
    int typed = 0;
    while (1) {
        printf("  %s%3d%s  ", UI_GREY, typed + 1, UI_RESET);
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        line[strcspn(line, "\r\n")] = '\0';
        if (strcmp(line, ".") == 0) break;
        sb_add(&text, line);
        sb_add(&text, "\n");
        typed++;
    }

    if (typed == 0 && !keep) {
        ui_note("Nothing typed.");
        sb_free(&text);
        return;
    }

    Graph g;
    graph_init(&g);
    ParseNotes notes;
    notes_init(&notes);
    int added = rxntext_parse(&g, text.data, &notes);

    printf("\n");
    show_notes(&notes);
    ui_note("Read %d reaction%s over %d molecules.", added, added == 1 ? "" : "s",
            g.n_mols);

    if (g.n_mols > 0) {
        char target[NAME_LEN];
        if (ui_prompt("\n  Target molecule: ", target, sizeof(target)) && target[0])
            plan_target(&g, target);
    }

    notes_free(&notes);
    graph_free(&g);
    sb_free(&text);
}

static void run_demo(const Graph *g) {
    const char *targets[] = {"Aspirin", "Paracetamol", "Ibuprofen", "Lidocaine",
                             "Convergent_Heterocycle_API", "Unreachable_Taxol_Analog"};
    scenarios_run_all();
    for (int i = 0; i < 6; i++) plan_target(g, targets[i]);
    benchmark_run(OUT_DIR "/benchmark.csv");
}

static void show_help(void) {
    ui_rule("About");
    printf("  Given a molecule you want to make and a list of reactions, this\n");
    printf("  program finds a way to build it from chemicals you can buy.\n\n");
    printf("  It runs %sthree%s solvers on every question:\n\n", UI_BOLD, UI_RESET);
    printf("    %sflattened Dijkstra%s  the obvious approach, and wrong: a reaction\n",
           UI_RED, UI_RESET);
    printf("                        needs ALL its reactants, a path arrives from one\n");
    printf("    %sB-Path%s              the fix: a reaction fires only when every\n",
           UI_GREEN, UI_RESET);
    printf("                        reactant is ready\n");
    printf("    %sPareto%s              every worthwhile trade-off between cost and\n",
           UI_CYAN, UI_RESET);
    printf("                        environmental hazard\n");
    ui_note("Files are written to ./output as Graphviz .dot and .csv.");
    ui_note("Run with --demo, --scenarios, --benchmark or --query NAME to skip"
            " this menu.");
}

static void menu(const Graph *g) {
    char line[128];

    ui_banner("RETROSYNTHESIS PATHWAY OPTIMIZER",
              "hypergraph search over a chemical reaction network");
    graph_print_summary(g);

    while (1) {
        /* The menu is reprinted under whatever the last action produced,
         * rather than clearing the screen: results stay readable and can
         * be scrolled back to. */
        ui_rule(NULL);
        printf("   %s1%s  Plan a synthesis         %sall three solvers on one target%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s2%s  Browse molecules         %salphabetical, via a BST%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s3%s  Search by prefix         %svia a Trie%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s4%s  Write your own network   %stype reactions and solve them%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s5%s  Boundary scenarios       %sT1-T5, where Dijkstra fails%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s6%s  Benchmark                %stiming and memory at scale%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s7%s  Full demo                %severything, end to end%s\n",
               UI_BOLD, UI_RESET, UI_GREY, UI_RESET);
        printf("   %s8%s  About\n", UI_BOLD, UI_RESET);
        printf("   %s0%s  Quit\n", UI_BOLD, UI_RESET);

        if (!ui_prompt("\n  > ", line, sizeof(line))) return;
        if (line[0] == '\0') continue;

        switch (atoi(line)) {
        case 1:
            if (ui_prompt("  Target (name or SMILES): ", line, sizeof(line)) && line[0])
                plan_target(g, line);
            break;
        case 2: list_molecules(g); break;
        case 3:
            if (ui_prompt("  Prefix: ", line, sizeof(line)) && line[0])
                search_prefix(g, line);
            break;
        case 4: write_your_own(g); break;
        case 5: scenarios_run_all(); break;
        case 6: benchmark_run(OUT_DIR "/benchmark.csv"); break;
        case 7: run_demo(g); break;
        case 8: show_help(); break;
        case 0:
            printf("\n  %sBye.%s\n\n", UI_GREY, UI_RESET);
            return;
        default:
            ui_error("'%s' is not one of the options.", line);
            continue;
        }
        ui_pause();
    }
}

static void usage(const char *prog) {
    printf("Usage: %s [options]\n\n"
           "With no options the interactive menu opens.\n\n"
           "  --query NAME    plan one target and print the result\n"
           "  --scenarios     run the boundary cases T1-T5\n"
           "  --benchmark     run the scaling benchmark\n"
           "  --demo          scenarios, example targets and benchmark\n"
           "  --data DIR      read molecules.csv and reactions.csv from DIR\n\n"
           "Colour and animation switch off automatically when the output is\n"
           "not a terminal, or when NO_COLOR is set.\n",
           prog);
}

int main(int argc, char **argv) {
    const char *data_dir = NULL;
    const char *action = "menu";
    const char *query = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) {
            data_dir = argv[++i];
        } else if (strcmp(argv[i], "--query") == 0 && i + 1 < argc) {
            action = "query";
            query = argv[++i];
        } else if (strcmp(argv[i], "--demo") == 0 || strcmp(argv[i], "--scenarios") == 0 ||
                   strcmp(argv[i], "--benchmark") == 0) {
            action = argv[i] + 2;
        } else {
            usage(argv[0]);
            return strcmp(argv[i], "--help") == 0 ? 0 : 1;
        }
    }

    ui_init();
    make_dir(OUT_DIR);

    if (strcmp(action, "scenarios") == 0) return scenarios_run_all() == N_SCENARIOS ? 0 : 1;
    if (strcmp(action, "benchmark") == 0) {
        benchmark_run(OUT_DIR "/benchmark.csv");
        return 0;
    }

    Graph g;
    graph_init(&g);
    data_dir = find_data_dir(data_dir);
    if (load_from_dir(&g, data_dir) != 0) {
        graph_free(&g);
        return 1;
    }

    if (strcmp(action, "menu") == 0) {
        menu(&g);
    } else if (strcmp(action, "query") == 0) {
        graph_print_summary(&g);
        plan_target(&g, query);
    } else {
        graph_print_summary(&g);
        run_demo(&g);
    }

    graph_free(&g);
    return 0;
}
