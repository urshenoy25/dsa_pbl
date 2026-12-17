/* dijkstra.h - BASELINE solver: ordinary Dijkstra on a "flattened" graph.
 *
 * Every reaction {A, B} -> P is treated as two separate edges A -> P and
 * B -> P. Dijkstra then only needs ONE reactant to reach P, so it can pick
 * a reaction whose other reactants can never be made. This is the flaw the
 * project demonstrates. After solving we check the route and report whether
 * it is actually executable.
 *
 * Time: O((V + R) log V) with a binary heap, R = total reactant entries. */
#ifndef DIJKSTRA_H
#define DIJKSTRA_H

#include "ds/vector.h"
#include "graph.h"

/* How good the route Dijkstra returned really is. Flattening fails in two
 * different ways, so two different bad verdicts are needed. */
typedef enum {
    ROUTE_EXECUTABLE,   /* a complete plan: every step is listed */
    ROUTE_INCOMPLETE,   /* reactants are obtainable but steps that make them
                         * are missing, so the claimed cost is too low */
    ROUTE_IMPOSSIBLE    /* a reactant can never be bought or made */
} RouteVerdict;

const char *route_verdict_text(RouteVerdict v);

typedef struct {
    int reachable;          /* Dijkstra found a path to the target */
    RouteVerdict verdict;   /* how usable that path actually is */
    double cost;            /* cost Dijkstra claims (ignores co-reactants) */
    IntVec route;           /* reactions on the path, in synthesis order */
    char *makeable;         /* makeable[m] for every molecule (printing/DOT) */
} DijkstraResult;

void dijkstra_solve(const Graph *g, int target, DijkstraResult *res);
void dijkstra_print(const Graph *g, const DijkstraResult *res);
void dijkstra_free(DijkstraResult *res);

#endif
