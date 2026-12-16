/**
 * @file hash_map.c
 * @brief FNV-1a open-addressing hash map implementation.
 *
 * FNV-1a produces excellent avalanche behavior for SMILES strings (which share
 * common prefixes like "C", "CC", "CCC"). Open addressing with linear probing
 * keeps the data compact in cache-friendly contiguous memory.
 */
#define _POSIX_C_SOURCE 200809L
#include "hash_map.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* FNV-1a 32-bit hash */
static uint32_t fnv1a(const char *str) {
    uint32_t hash = 2166136261u;
    while (*str) {
        hash ^= (uint8_t)(*str++);
        hash *= 16777619u;
    }
    return hash;
}

HashMap *hash_map_create(void) {
    HashMap *map = (HashMap *)malloc(sizeof(HashMap));
    if (!map) return NULL;
    map->capacity = HASH_MAP_INIT_CAP;
    map->size = 0;
    map->buckets = (HashEntry *)malloc(sizeof(HashEntry) * map->capacity);
    if (!map->buckets) { free(map); return NULL; }
    for (int i = 0; i < map->capacity; i++) {
        map->buckets[i].key   = NULL;
        map->buckets[i].value = HASH_MAP_EMPTY;
    }
    return map;
}

void hash_map_destroy(HashMap *map) {
    if (!map) return;
    for (int i = 0; i < map->capacity; i++) {
        if (map->buckets[i].key &&
            map->buckets[i].value != HASH_MAP_DELETED) {
            free(map->buckets[i].key);
        }
    }
    free(map->buckets);
    free(map);
}

static int probe(const HashMap *map, const char *key) {
    uint32_t h = fnv1a(key) % (uint32_t)map->capacity;
    int i = (int)h;
    while (map->buckets[i].value != HASH_MAP_EMPTY) {
        if (map->buckets[i].value != HASH_MAP_DELETED &&
            map->buckets[i].key &&
            strcmp(map->buckets[i].key, key) == 0)
            return i;
        i = (i + 1) % map->capacity;
        if (i == (int)h) break;  /* Full table */
    }
    return -1;
}

int hash_map_get(const HashMap *map, const char *key) {
    int idx = probe(map, key);
    return (idx >= 0) ? map->buckets[idx].value : -1;
}

static int _resize(HashMap *map) {
    int old_cap = map->capacity;
    HashEntry *old = map->buckets;
    map->capacity *= 2;
    map->size = 0;
    map->buckets = (HashEntry *)calloc(map->capacity, sizeof(HashEntry));
    if (!map->buckets) return -1;
    for (int i = 0; i < map->capacity; i++) {
        map->buckets[i].value = HASH_MAP_EMPTY;
        map->buckets[i].key   = NULL;
    }
    for (int i = 0; i < old_cap; i++) {
        if (old[i].key && old[i].value >= 0) {
            hash_map_put(map, old[i].key, old[i].value);
            free(old[i].key);
        }
    }
    free(old);
    return 0;
}

int hash_map_put(HashMap *map, const char *key, int value) {
    if ((double)map->size / map->capacity >= HASH_MAP_LOAD_FACTOR) {
        if (_resize(map) != 0) return -1;
    }
    uint32_t h = fnv1a(key) % (uint32_t)map->capacity;
    int i = (int)h;
    while (map->buckets[i].value != HASH_MAP_EMPTY &&
           map->buckets[i].value != HASH_MAP_DELETED) {
        if (map->buckets[i].key && strcmp(map->buckets[i].key, key) == 0) {
            map->buckets[i].value = value; /* Update */
            return 0;
        }
        i = (i + 1) % map->capacity;
    }
    map->buckets[i].key = strdup(key);
    if (!map->buckets[i].key) return -1;
    map->buckets[i].value = value;
    map->size++;
    return 0;
}

int hash_map_size(const HashMap *map) {
    return map ? map->size : 0;
}
