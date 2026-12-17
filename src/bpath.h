/* bpath.h - PROPOSED solver: shortest B-hyperpath (Dijkstra for hypergraphs).
 *
 * Each reaction keeps a counter of reactants that are not yet finalised.
 * A reaction "fires" only when its counter reaches 0, i.e. when ALL
 * reactants are available. Its cost is then
 *     reaction cost + sum of the reactants' costs.
 * A visited (done) array stops cycles such as A <-> B.
 *
 * The search cost counts a shared intermediate once per use ("tree cost").
 * The final plan counts it only once ("plan cost"), which is the real price.
 *
 * Time: O((V + R) log V) with a binary heap, R = total reactant entries. */
#ifndef BPATH_H
#define BPATH_H

#include "graph.h"
#include "plan.h"

typedef struct {
    int reachable;
    double tree_cost;   /* additive cost used during the search */
    Plan plan;          /* reactions in synthesis order + true plan cost */
} BPathResult;

void bpath_solve(const Graph *g, int target, BPathResult *res);
void bpath_print(const Graph *g, const BPathResult *res);
void bpath_free(BPathResult *res);

#endif
