/* benchmark.h - Random networks of growing size: compares running time and
 * correctness of flattened Dijkstra vs. B-Path, and memory of adjacency
 * lists vs. an incidence matrix. Uses its own random generator so results
 * are identical on every operating system. */
#ifndef BENCHMARK_H
#define BENCHMARK_H

void benchmark_run(const char *csv_path);

#endif
