/* graph.h - The reaction network as a directed hypergraph.
 *
 * Molecule = vertex. Reaction = hyperedge {reactants} -> product.
 * A reaction can only run when ALL of its reactants are available
 * (an "AND" condition), which is what makes this a hypergraph and not
 * an ordinary graph.
 *
 * Storage (all dynamic, no fixed limits except reactants per reaction):
 *   mols[], rxns[]  - dynamic arrays
 *   uses[m]         - linked list of reactions that CONSUME molecule m
 *   makes[m]        - linked list of reactions that PRODUCE molecule m
 *   index           - hash map: name or SMILES -> molecule id
 */
#ifndef GRAPH_H
#define GRAPH_H

#include "ds/hashmap.h"
#include "ds/list.h"

#define NAME_LEN 64
#define SMILES_LEN 128
#define MAX_REACTANTS 8
#define INF 1e18

typedef struct {
    char name[NAME_LEN];
    char smiles[SMILES_LEN];
    int purchasable;      /* 1 if it can be bought */
    double cost;          /* purchase cost */
    double hazard;        /* purchase hazard (0 = safe, 10 = very toxic) */
} Molecule;

typedef struct {
    char name[NAME_LEN];
    int reactants[MAX_REACTANTS];
    int n_reactants;
    int product;
    double cost;          /* cost of running the reaction */
    double hazard;        /* green-chemistry hazard of the reaction */
} Reaction;

typedef struct {
    Molecule *mols;
    int n_mols, cap_mols;
    Reaction *rxns;
    int n_rxns, cap_rxns;
    List *uses;
    List *makes;
    HashMap index;
} Graph;

void graph_init(Graph *g);
void graph_free(Graph *g);

/* smiles may be NULL (the name is used instead). Returns the molecule id. */
int graph_add_molecule(Graph *g, const char *name, const char *smiles,
                       int purchasable, double cost, double hazard);

/* Returns the reaction id, or -1 if the reaction is malformed. */
int graph_add_reaction(Graph *g, const char *name, const int *reactants,
                       int n_reactants, int product, double cost, double hazard);

/* Look up a molecule by name or SMILES. Returns -1 if not found. */
int graph_find(const Graph *g, const char *name_or_smiles);

/* Make `alias` a second way to look up molecule `id` (used to attach a
 * SMILES string to a molecule that was first seen by name). */
void graph_add_alias(Graph *g, int id, const char *alias);

/* Breadth-first search (queue) that marks every molecule that can really be
 * made from purchasable ones, respecting the AND rule. makeable[] has n_mols
 * entries. Returns how many molecules are makeable. */
int graph_makeable(const Graph *g, char *makeable);

/* Number of independent sub-networks (Union-Find over reactions). */
int graph_count_families(const Graph *g);

void graph_print_summary(const Graph *g);
void graph_print_reaction(const Graph *g, int rxn_id);

#endif
