/* pareto.h - INNOVATION: two-objective search (cost AND hazard).
 *
 * Instead of one best cost per molecule we keep a "Pareto front": the list
 * of (cost, hazard) options where no option is both cheaper and safer than
 * another. When all reactants of a reaction have options, every combination
 * is tried and the front of the product is updated. A queue holds molecules
 * whose front changed (label-correcting search, like Bellman-Ford with a queue).
 *
 * The result shows the trade-off: cheap-but-toxic vs. green-but-expensive. */
#ifndef PARETO_H
#define PARETO_H

#include "graph.h"
#include "plan.h"

#define MAX_FRONT 16   /* max options kept per molecule */

/* The search compares additive (tree) costs; the reported cost/hazard are
 * the real plan values where a shared intermediate is paid for once. */
typedef struct {
    double cost;
    double hazard;
    Plan plan;         /* reactions in synthesis order */
} ParetoRoute;

typedef struct {
    ParetoRoute *routes;   /* sorted by cost, cheapest first */
    int n;
} ParetoResult;

void pareto_solve(const Graph *g, int target, ParetoResult *res);
void pareto_print(const Graph *g, const ParetoResult *res);
void pareto_export_csv(const Graph *g, const ParetoResult *res, const char *filename);
void pareto_free(ParetoResult *res);

#endif
