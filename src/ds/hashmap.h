/* hashmap.h - Hash table mapping strings to ints.
 * Collisions are handled by separate chaining (a linked list per bucket).
 * The table doubles its bucket count when the load factor passes 0.75.
 * put/get: O(1) on average. Used to look up molecules by name or SMILES. */
#ifndef HASHMAP_H
#define HASHMAP_H

typedef struct HashEntry {
    char *key;
    int value;
    struct HashEntry *next;
} HashEntry;

typedef struct {
    HashEntry **buckets;
    int n_buckets;
    int size;
} HashMap;

void hashmap_init(HashMap *m);
void hashmap_put(HashMap *m, const char *key, int value);   /* insert or update */
int  hashmap_get(const HashMap *m, const char *key);        /* -1 if missing */
void hashmap_free(HashMap *m);

#endif
