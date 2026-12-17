#include "heap.h"
#include "../util.h"

#include <stdlib.h>

void heap_init(MinHeap *h) {
    h->items = NULL;
    h->size = 0;
    h->capacity = 0;
}

static void swap_items(HeapItem *a, HeapItem *b) {
    HeapItem tmp = *a;
    *a = *b;
    *b = tmp;
}

void heap_push(MinHeap *h, double key, int value) {
    if (h->size == h->capacity) {
        h->capacity = h->capacity ? h->capacity * 2 : 16;
        h->items = xrealloc(h->items, sizeof(HeapItem) * h->capacity);
    }
    int i = h->size++;
    h->items[i].key = key;
    h->items[i].value = value;

    /* sift up: swap with parent while smaller than parent */
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (h->items[parent].key <= h->items[i].key) break;
        swap_items(&h->items[parent], &h->items[i]);
        i = parent;
    }
}

HeapItem heap_pop(MinHeap *h) {
    HeapItem top = h->items[0];
    h->items[0] = h->items[--h->size];

    /* sift down: swap with the smaller child while larger than it */
    int i = 0;
    while (1) {
        int left = 2 * i + 1;
        int right = 2 * i + 2;
        int smallest = i;
        if (left < h->size && h->items[left].key < h->items[smallest].key) smallest = left;
        if (right < h->size && h->items[right].key < h->items[smallest].key) smallest = right;
        if (smallest == i) break;
        swap_items(&h->items[i], &h->items[smallest]);
        i = smallest;
    }
    return top;
}

int heap_empty(const MinHeap *h) {
    return h->size == 0;
}

void heap_free(MinHeap *h) {
    free(h->items);
    heap_init(h);
}
