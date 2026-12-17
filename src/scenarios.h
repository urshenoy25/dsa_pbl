/* scenarios.h - The five small boundary-case networks (T1..T5) that show
 * where flattened Dijkstra goes wrong and B-Path gets it right. */
#ifndef SCENARIOS_H
#define SCENARIOS_H

#define N_SCENARIOS 5

/* Build, solve and check scenario id (1..5). verbose=1 prints details and
 * writes .dot files to output/. Returns 1 if the scenario passes. */
int scenario_run(int id, int verbose);

/* Run all five with output. Returns how many passed. */
int scenarios_run_all(void);

#endif
