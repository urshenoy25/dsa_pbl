/**
 * @file min_heap.c
 * @brief Indexed binary min-heap with O(log N) decrease-key.
 *
 * The pos[] array maps vertex IDs to their current index in the heap array,
 * enabling O(1) location and O(log N) sift-up after decrease-key.
 * This is the standard Dijkstra priority-queue implementation.
 */
#include "min_heap.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

MinHeap *min_heap_create(int max_vertices) {
    MinHeap *h = (MinHeap *)malloc(sizeof(MinHeap));
    if (!h) return NULL;
    h->max_v    = max_vertices;
    h->size     = 0;
    h->capacity = max_vertices + 1;
    h->data = (HeapNode *)malloc(sizeof(HeapNode) * h->capacity);
    h->pos  = (int *)malloc(sizeof(int) * max_vertices);
    if (!h->data || !h->pos) {
        free(h->data); free(h->pos); free(h);
        return NULL;
    }
    for (int i = 0; i < max_vertices; i++) h->pos[i] = HEAP_NOT_PRESENT;
    return h;
}

void min_heap_destroy(MinHeap *heap) {
    if (!heap) return;
    free(heap->data);
    free(heap->pos);
    free(heap);
}

int min_heap_empty(const MinHeap *heap) {
    return heap->size == 0;
}

static void swap(MinHeap *h, int i, int j) {
    HeapNode tmp = h->data[i];
    h->data[i] = h->data[j];
    h->data[j] = tmp;
    h->pos[h->data[i].vertex] = i;
    h->pos[h->data[j].vertex] = j;
}

static void sift_up(MinHeap *h, int i) {
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (h->data[parent].cost > h->data[i].cost) {
            swap(h, parent, i);
            i = parent;
        } else break;
    }
}

static void sift_down(MinHeap *h, int i) {
    while (1) {
        int smallest = i;
        int left  = 2 * i + 1;
        int right = 2 * i + 2;
        if (left  < h->size && h->data[left].cost  < h->data[smallest].cost) smallest = left;
        if (right < h->size && h->data[right].cost < h->data[smallest].cost) smallest = right;
        if (smallest == i) break;
        swap(h, i, smallest);
        i = smallest;
    }
}

int min_heap_insert(MinHeap *heap, int vertex, double cost, double hazard) {
    if (heap->size >= heap->capacity) return -1;
    if (vertex < 0 || vertex >= heap->max_v) return -1;
    if (heap->pos[vertex] != HEAP_NOT_PRESENT) return -1; /* Already present */
    int i = heap->size++;
    heap->data[i].vertex = vertex;
    heap->data[i].cost   = cost;
    heap->data[i].hazard = hazard;
    heap->pos[vertex] = i;
    sift_up(heap, i);
    return 0;
}

int min_heap_extract_min(MinHeap *heap, HeapNode *out) {
    if (heap->size == 0) return -1;
    *out = heap->data[0];
    heap->pos[out->vertex] = HEAP_NOT_PRESENT;
    heap->size--;
    if (heap->size > 0) {
        heap->data[0] = heap->data[heap->size];
        heap->pos[heap->data[0].vertex] = 0;
        sift_down(heap, 0);
    }
    return 0;
}

int min_heap_decrease_key(MinHeap *heap, int vertex, double new_cost, double new_hazard) {
    if (vertex < 0 || vertex >= heap->max_v) return -1;
    int i = heap->pos[vertex];
    if (i == HEAP_NOT_PRESENT) return -1;
    if (new_cost >= heap->data[i].cost) return 0; /* No improvement */
    heap->data[i].cost   = new_cost;
    heap->data[i].hazard = new_hazard;
    sift_up(heap, i);
    return 0;
}

int min_heap_contains(const MinHeap *heap, int vertex) {
    if (vertex < 0 || vertex >= heap->max_v) return 0;
    return heap->pos[vertex] != HEAP_NOT_PRESENT;
}
