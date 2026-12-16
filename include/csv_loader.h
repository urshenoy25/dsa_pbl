/**
 * @file csv_loader.h
 * @brief CSV dataset loader for molecular species and chemical reactions.
 *
 * Loads molecules.csv and reactions.csv into a Hypergraph while indexing
 * both canonical SMILES and human-readable molecule names in a HashMap
 * for O(1) average-case vertex ID resolution.
 */
#ifndef CSV_LOADER_H
#define CSV_LOADER_H

#include "hypergraph.h"
#include "hash_map.h"

/**
 * @brief Load molecules from CSV into Hypergraph and index SMILES + name in HashMap.
 *
 * Expected CSV header: smiles,name,purchasable,buy_cost,buy_hazard
 * Maps both smiles -> vertex_id and name -> vertex_id in `map`.
 *
 * @param filepath  Path to molecules CSV file.
 * @param hg        Initialized Hypergraph to populate.
 * @param map       Initialized HashMap to populate.
 * @return          Number of molecules loaded (>= 0), or -1 on error.
 */
int csv_load_molecules(const char *filepath, Hypergraph *hg, HashMap *map);

/**
 * @brief Load reactions from CSV into Hypergraph, resolving molecules via HashMap.
 *
 * Expected CSV header:
 *   rxn_id,name,reactants,product,reaction_cost,green_hazard,yield_pct,solvent_class
 * Splits semicolon-separated `reactants` and resolves every molecule ID in O(1)
 * via hash_map_get().
 *
 * @param filepath  Path to reactions CSV file.
 * @param hg        Hypergraph populated with molecule vertices.
 * @param map       HashMap mapping SMILES/names to vertex IDs.
 * @return          Number of reactions loaded (>= 0), or -1 on error.
 */
int csv_load_reactions(const char *filepath, Hypergraph *hg, const HashMap *map);

/**
 * @brief Convenience wrapper: init Hypergraph, load molecules & reactions, build adjacency.
 *
 * @param molecules_csv  Path to molecules CSV file.
 * @param reactions_csv  Path to reactions CSV file.
 * @param hg             Hypergraph struct to initialize and populate.
 * @param map            Initialized HashMap to populate with SMILES & name keys.
 * @return               0 on success, -1 on failure.
 */
int csv_load_network(const char *molecules_csv, const char *reactions_csv,
                     Hypergraph *hg, HashMap *map);

#endif /* CSV_LOADER_H */
