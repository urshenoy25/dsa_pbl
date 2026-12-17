/* plan.h - A synthesis plan: the reactions needed to make a target,
 * listed in the order a chemist would run them (reactants before products).
 * Also exports plans/routes as Graphviz .dot files. */
#ifndef PLAN_H
#define PLAN_H

#include "ds/vector.h"
#include "graph.h"

typedef struct {
    IntVec steps;     /* reaction ids in synthesis order */
    double cost;      /* total cost; shared intermediates are paid for once */
    double hazard;    /* total hazard, counted the same way */
} Plan;

void plan_init(Plan *p);
void plan_free(Plan *p);

/* made_by[m] = reaction used to make molecule m, or -1 if it is bought.
 * Builds the plan with an iterative post-order depth-first search (stack). */
void plan_build(const Graph *g, int target, const int *made_by, Plan *p);
void plan_print(const Graph *g, const Plan *p);

/* Write the given reactions as a Graphviz graph. Molecules with
 * makeable[m] == 0 are drawn in red. makeable may be NULL. */
void export_dot(const Graph *g, const IntVec *reactions, int target,
                const char *makeable, const char *filename);

#endif
