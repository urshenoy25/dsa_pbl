#include "graph.h"
#include "ds/dsu.h"
#include "ds/queue.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void graph_init(Graph *g) {
    g->mols = NULL;
    g->n_mols = g->cap_mols = 0;
    g->rxns = NULL;
    g->n_rxns = g->cap_rxns = 0;
    g->uses = NULL;
    g->makes = NULL;
    hashmap_init(&g->index);
}

void graph_free(Graph *g) {
    for (int i = 0; i < g->n_mols; i++) {
        list_free(&g->uses[i]);
        list_free(&g->makes[i]);
    }
    free(g->mols);
    free(g->rxns);
    free(g->uses);
    free(g->makes);
    hashmap_free(&g->index);
    g->mols = NULL;
    g->rxns = NULL;
    g->uses = g->makes = NULL;
    g->n_mols = g->cap_mols = g->n_rxns = g->cap_rxns = 0;
}

int graph_add_molecule(Graph *g, const char *name, const char *smiles,
                       int purchasable, double cost, double hazard) {
    if (!smiles) smiles = name;

    int existing = graph_find(g, name);
    if (existing >= 0) return existing;

    if (g->n_mols == g->cap_mols) {
        g->cap_mols = g->cap_mols ? g->cap_mols * 2 : 16;
        g->mols = xrealloc(g->mols, sizeof(Molecule) * g->cap_mols);
        g->uses = xrealloc(g->uses, sizeof(List) * g->cap_mols);
        g->makes = xrealloc(g->makes, sizeof(List) * g->cap_mols);
    }

    int id = g->n_mols++;
    Molecule *m = &g->mols[id];
    copy_str(m->name, name, NAME_LEN);
    copy_str(m->smiles, smiles, SMILES_LEN);
    m->purchasable = purchasable;
    m->cost = cost;
    m->hazard = hazard;
    list_init(&g->uses[id]);
    list_init(&g->makes[id]);

    hashmap_put(&g->index, name, id);
    hashmap_put(&g->index, smiles, id);
    return id;
}

int graph_add_reaction(Graph *g, const char *name, const int *reactants,
                       int n_reactants, int product, double cost, double hazard) {
    if (n_reactants < 1 || n_reactants > MAX_REACTANTS) return -1;
    if (product < 0 || product >= g->n_mols) return -1;
    for (int i = 0; i < n_reactants; i++)
        if (reactants[i] < 0 || reactants[i] >= g->n_mols) return -1;

    if (g->n_rxns == g->cap_rxns) {
        g->cap_rxns = g->cap_rxns ? g->cap_rxns * 2 : 16;
        g->rxns = xrealloc(g->rxns, sizeof(Reaction) * g->cap_rxns);
    }

    int id = g->n_rxns++;
    Reaction *r = &g->rxns[id];
    copy_str(r->name, name, NAME_LEN);
    r->n_reactants = n_reactants;
    r->product = product;
    r->cost = cost;
    r->hazard = hazard;
    for (int i = 0; i < n_reactants; i++) {
        r->reactants[i] = reactants[i];
        list_push(&g->uses[reactants[i]], id);
    }
    list_push(&g->makes[product], id);
    return id;
}

int graph_find(const Graph *g, const char *name_or_smiles) {
    return hashmap_get(&g->index, name_or_smiles);
}

void graph_add_alias(Graph *g, int id, const char *alias) {
    if (id < 0 || id >= g->n_mols || !*alias) return;
    hashmap_put(&g->index, alias, id);
    if (strcmp(g->mols[id].name, g->mols[id].smiles) == 0)
        copy_str(g->mols[id].smiles, alias, SMILES_LEN);
}

int graph_makeable(const Graph *g, char *makeable) {
    /* need[r] = how many reactants of reaction r are still missing */
    int *need = xmalloc(sizeof(int) * (g->n_rxns > 0 ? g->n_rxns : 1));
    for (int r = 0; r < g->n_rxns; r++) need[r] = g->rxns[r].n_reactants;

    Queue q;
    queue_init(&q);
    int count = 0;
    for (int m = 0; m < g->n_mols; m++) {
        makeable[m] = (char)g->mols[m].purchasable;
        if (makeable[m]) {
            queue_push(&q, m);
            count++;
        }
    }

    while (!queue_empty(&q)) {
        int u = queue_pop(&q);
        for (ListNode *n = g->uses[u].head; n; n = n->next) {
            int r = n->value;
            if (--need[r] > 0) continue;          /* still missing a reactant */
            int p = g->rxns[r].product;
            if (!makeable[p]) {
                makeable[p] = 1;
                queue_push(&q, p);
                count++;
            }
        }
    }

    queue_free(&q);
    free(need);
    return count;
}

int graph_count_families(const Graph *g) {
    DSU d;
    dsu_init(&d, g->n_mols);
    for (int r = 0; r < g->n_rxns; r++)
        for (int i = 0; i < g->rxns[r].n_reactants; i++)
            dsu_unite(&d, g->rxns[r].reactants[i], g->rxns[r].product);
    int families = d.n_sets;
    dsu_free(&d);
    return families;
}

void graph_print_summary(const Graph *g) {
    int purchasable = 0;
    for (int m = 0; m < g->n_mols; m++) purchasable += g->mols[m].purchasable;

    char *makeable = xmalloc(g->n_mols > 0 ? g->n_mols : 1);
    int n_makeable = graph_makeable(g, makeable);
    free(makeable);

    ui_key_value("Molecules", "%s%d%s  (%d purchasable)", UI_BOLD, g->n_mols,
                 UI_RESET, purchasable);
    ui_key_value("Reactions", "%s%d%s", UI_BOLD, g->n_rxns, UI_RESET);
    ui_key_value("Makeable", "%s%d%s of %d   %s(BFS with a queue)%s", UI_BOLD,
                 n_makeable, UI_RESET, g->n_mols, UI_GREY, UI_RESET);
    ui_key_value("Families", "%s%d%s   %s(Union-Find)%s", UI_BOLD,
                 graph_count_families(g), UI_RESET, UI_GREY, UI_RESET);
    ui_key_value("Hash map", "%d keys in %d buckets", g->index.size, g->index.n_buckets);
}

void graph_print_reaction(const Graph *g, int rxn_id) {
    const Reaction *r = &g->rxns[rxn_id];
    printf("%s%s%s\n", UI_BLUE, r->name, UI_RESET);
    printf("       ");
    for (int i = 0; i < r->n_reactants; i++)
        printf("%s%s", i ? " + " : "", g->mols[r->reactants[i]].name);
    printf(" %s%s%s %s%s  %s(cost %.2f, hazard %.2f)%s\n",
           UI_CYAN, ui_fancy() ? "→" : "->", UI_RESET,
           UI_BOLD, g->mols[r->product].name,
           UI_GREY, r->cost, r->hazard, UI_RESET);
}
