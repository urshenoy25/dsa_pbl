/* heap.h - Binary min-heap (priority queue) of (key, value) pairs.
 * The smallest key is always at index 0.
 * push/pop: O(log n). Used by Dijkstra and the B-Path solver.
 *
 * Instead of "decrease-key" we use lazy deletion: push the vertex again
 * with its new, smaller cost and skip old copies when they are popped. */
#ifndef HEAP_H
#define HEAP_H

typedef struct {
    double key;
    int value;
} HeapItem;

typedef struct {
    HeapItem *items;
    int size;
    int capacity;
} MinHeap;

void     heap_init(MinHeap *h);
void     heap_push(MinHeap *h, double key, int value);
HeapItem heap_pop(MinHeap *h);     /* caller must check heap_empty first */
int      heap_empty(const MinHeap *h);
void     heap_free(MinHeap *h);

#endif
