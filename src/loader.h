/* loader.h - Read the reaction network from two CSV files.
 *
 * molecules.csv : smiles,name,purchasable,buy_cost,buy_hazard
 * reactions.csv : rxn_id,name,reactants,product,reaction_cost,green_hazard[,...]
 *                 (reactants are separated by ';', given as name or SMILES)
 *
 * Handles quoted fields ("2,6-Dimethylaniline"), Windows CRLF line endings,
 * blank lines and lines starting with '#'. */
#ifndef LOADER_H
#define LOADER_H

#include "graph.h"

/* Returns 0 on success, -1 on error (a message is printed). */
int load_network(Graph *g, const char *molecules_csv, const char *reactions_csv);

#endif
