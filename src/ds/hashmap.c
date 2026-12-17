#include "hashmap.h"
#include "../util.h"

#include <stdlib.h>
#include <string.h>

/* djb2 string hash by Dan Bernstein */
static unsigned long hash_string(const char *s) {
    unsigned long h = 5381;
    while (*s) h = h * 33 + (unsigned char)*s++;
    return h;
}

void hashmap_init(HashMap *m) {
    m->n_buckets = 16;
    m->size = 0;
    m->buckets = xcalloc(m->n_buckets, sizeof(HashEntry *));
}

static void rehash(HashMap *m) {
    int old_n = m->n_buckets;
    HashEntry **old = m->buckets;

    m->n_buckets = old_n * 2;
    m->buckets = xcalloc(m->n_buckets, sizeof(HashEntry *));

    /* move every entry into its new bucket (no new allocations needed) */
    for (int i = 0; i < old_n; i++) {
        HashEntry *e = old[i];
        while (e) {
            HashEntry *next = e->next;
            int b = (int)(hash_string(e->key) % (unsigned long)m->n_buckets);
            e->next = m->buckets[b];
            m->buckets[b] = e;
            e = next;
        }
    }
    free(old);
}

void hashmap_put(HashMap *m, const char *key, int value) {
    int b = (int)(hash_string(key) % (unsigned long)m->n_buckets);
    for (HashEntry *e = m->buckets[b]; e; e = e->next) {
        if (strcmp(e->key, key) == 0) {
            e->value = value;
            return;
        }
    }

    HashEntry *e = xmalloc(sizeof(HashEntry));
    size_t len = strlen(key) + 1;
    e->key = xmalloc(len);
    memcpy(e->key, key, len);
    e->value = value;
    e->next = m->buckets[b];
    m->buckets[b] = e;
    m->size++;

    if (m->size * 4 > m->n_buckets * 3) rehash(m);
}

int hashmap_get(const HashMap *m, const char *key) {
    int b = (int)(hash_string(key) % (unsigned long)m->n_buckets);
    for (HashEntry *e = m->buckets[b]; e; e = e->next)
        if (strcmp(e->key, key) == 0) return e->value;
    return -1;
}

void hashmap_free(HashMap *m) {
    for (int i = 0; i < m->n_buckets; i++) {
        HashEntry *e = m->buckets[i];
        while (e) {
            HashEntry *next = e->next;
            free(e->key);
            free(e);
            e = next;
        }
    }
    free(m->buckets);
    m->buckets = NULL;
    m->n_buckets = 0;
    m->size = 0;
}
