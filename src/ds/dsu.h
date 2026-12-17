/* dsu.h - Disjoint Set Union (Union-Find) with path compression and
 * union by rank. find/unite: almost O(1) (inverse Ackermann).
 * Used to count independent "reaction families" in the network. */
#ifndef DSU_H
#define DSU_H

typedef struct {
    int *parent;
    int *rank;
    int n;
    int n_sets;
} DSU;

void dsu_init(DSU *d, int n);
int  dsu_find(DSU *d, int x);
void dsu_unite(DSU *d, int a, int b);
void dsu_free(DSU *d);

#endif
