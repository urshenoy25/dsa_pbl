/**
 * @file hash_map.h
 * @brief Open-addressing hash map: canonical SMILES string -> integer vertex ID.
 *
 * Uses FNV-1a hashing with linear probing for collision resolution.
 * Average-case O(1) lookup and insert; avoids O(N) linear scans or O(log N) BST.
 *
 * Pre-conditions:  map != NULL; key is a null-terminated C string.
 * Post-conditions: Lookup returns -1 if not found; insert assigns next vertex ID.
 * Complexity:      Time O(1) avg / O(N) worst; Space O(capacity).
 */
#ifndef HASH_MAP_H
#define HASH_MAP_H

#include <stdint.h>
#include <stddef.h>

#define HASH_MAP_EMPTY  (-1)
#define HASH_MAP_DELETED (-2)
#define HASH_MAP_LOAD_FACTOR 0.70   /* Resize when load exceeds 70% */
#define HASH_MAP_INIT_CAP    64

typedef struct HashEntry {
    char   *key;    /* SMILES string (heap-allocated copy) */
    int     value;  /* Vertex ID */
} HashEntry;

typedef struct HashMap {
    HashEntry *buckets;
    int        size;      /* Number of live entries */
    int        capacity;  /* Total slots */
} HashMap;

/**
 * @brief Allocate and initialize a new hash map.
 * @return Pointer to the new HashMap, or NULL on allocation failure.
 */
HashMap *hash_map_create(void);

/**
 * @brief Free all memory held by the hash map (including key copies).
 * @param map  Pointer to the HashMap to destroy.
 */
void hash_map_destroy(HashMap *map);

/**
 * @brief Look up a SMILES key.
 * @param map  The hash map.
 * @param key  Null-terminated SMILES string.
 * @return     The stored vertex ID, or -1 if not present.
 * Complexity: O(1) average.
 */
int hash_map_get(const HashMap *map, const char *key);

/**
 * @brief Insert or update a SMILES->ID mapping.
 * @param map    The hash map (may be reallocated on resize).
 * @param key    Null-terminated SMILES string.
 * @param value  Vertex ID to store.
 * @return       0 on success, -1 on allocation failure.
 * Complexity: O(1) amortized average.
 */
int hash_map_put(HashMap *map, const char *key, int value);

/**
 * @brief Return number of live entries.
 */
int hash_map_size(const HashMap *map);

#endif /* HASH_MAP_H */
