/**
 * @file min_heap.h
 * @brief Indexed binary min-heap supporting O(log N) extract-min and decrease-key.
 *
 * Uses an index map (pos[]) so that decrease-key can locate any element in O(1)
 * and sift it up in O(log N). This is critical for efficient Dijkstra and B-Path
 * frontier management.
 *
 * Pre-conditions:  heap != NULL; vertex IDs in [0, max_vertices).
 * Post-conditions: heap->size decreases by 1 on each extract_min.
 * Complexity:      extract_min O(log N), decrease_key O(log N), insert O(log N).
 */
#ifndef MIN_HEAP_H
#define MIN_HEAP_H

#include <float.h>
#include <stddef.h>

#define HEAP_NOT_PRESENT (-1)

typedef struct HeapNode {
    int    vertex;  /* Molecule vertex ID */
    double cost;    /* Current best cost (economic or combined) */
    double hazard;  /* Green hazard score (used by Pareto solver) */
} HeapNode;

typedef struct MinHeap {
    HeapNode *data;      /* Heap array */
    int      *pos;       /* pos[vertex] = index in data[], or HEAP_NOT_PRESENT */
    int       size;      /* Current number of elements */
    int       capacity;  /* Allocated slots */
    int       max_v;     /* Number of vertices (size of pos[]) */
} MinHeap;

/**
 * @brief Allocate and initialize a min-heap for up to max_vertices vertices.
 * @param max_vertices  Upper bound on vertex IDs.
 * @return              Pointer to new MinHeap, or NULL on failure.
 */
MinHeap *min_heap_create(int max_vertices);

/**
 * @brief Free all memory held by the heap.
 */
void min_heap_destroy(MinHeap *heap);

/**
 * @brief Check if the heap is empty.
 * @return 1 if empty, 0 otherwise.
 */
int min_heap_empty(const MinHeap *heap);

/**
 * @brief Insert a new vertex with the given cost.
 * @return 0 on success, -1 if vertex already present or on failure.
 */
int min_heap_insert(MinHeap *heap, int vertex, double cost, double hazard);

/**
 * @brief Extract the vertex with minimum cost.
 * @param out  Output node (vertex + cost + hazard).
 * @return     0 on success, -1 if heap is empty.
 */
int min_heap_extract_min(MinHeap *heap, HeapNode *out);

/**
 * @brief Decrease the cost of an already-present vertex.
 * If the new cost is not strictly less, this is a no-op.
 * @return 0 on success, -1 if vertex not present.
 */
int min_heap_decrease_key(MinHeap *heap, int vertex, double new_cost, double new_hazard);

/**
 * @brief Check if vertex is currently in the heap.
 */
int min_heap_contains(const MinHeap *heap, int vertex);

#endif /* MIN_HEAP_H */
