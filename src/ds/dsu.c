#include "dsu.h"
#include "../util.h"

#include <stdlib.h>

void dsu_init(DSU *d, int n) {
    d->parent = xmalloc(sizeof(int) * (n > 0 ? n : 1));
    d->rank = xcalloc(n > 0 ? n : 1, sizeof(int));
    d->n = n;
    d->n_sets = n;
    for (int i = 0; i < n; i++) d->parent[i] = i;
}

int dsu_find(DSU *d, int x) {
    int root = x;
    while (d->parent[root] != root) root = d->parent[root];
    /* path compression: point every node on the path directly at the root */
    while (d->parent[x] != root) {
        int next = d->parent[x];
        d->parent[x] = root;
        x = next;
    }
    return root;
}

void dsu_unite(DSU *d, int a, int b) {
    int ra = dsu_find(d, a);
    int rb = dsu_find(d, b);
    if (ra == rb) return;
    /* union by rank: attach the shorter tree under the taller one */
    if (d->rank[ra] < d->rank[rb]) {
        int t = ra;
        ra = rb;
        rb = t;
    }
    d->parent[rb] = ra;
    if (d->rank[ra] == d->rank[rb]) d->rank[ra]++;
    d->n_sets--;
}

void dsu_free(DSU *d) {
    free(d->parent);
    free(d->rank);
    d->parent = NULL;
    d->rank = NULL;
}
