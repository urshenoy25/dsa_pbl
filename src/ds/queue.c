#include "queue.h"
#include "../util.h"

#include <stdlib.h>

void queue_init(Queue *q) {
    q->data = NULL;
    q->capacity = 0;
    q->front = 0;
    q->size = 0;
}

static void queue_grow(Queue *q) {
    int new_cap = q->capacity ? q->capacity * 2 : 8;
    int *bigger = xmalloc(sizeof(int) * new_cap);
    /* copy elements in order, unwrapping the circle */
    for (int i = 0; i < q->size; i++)
        bigger[i] = q->data[(q->front + i) % q->capacity];
    free(q->data);
    q->data = bigger;
    q->capacity = new_cap;
    q->front = 0;
}

void queue_push(Queue *q, int value) {
    if (q->size == q->capacity) queue_grow(q);
    int back = (q->front + q->size) % q->capacity;
    q->data[back] = value;
    q->size++;
}

int queue_pop(Queue *q) {
    int value = q->data[q->front];
    q->front = (q->front + 1) % q->capacity;
    q->size--;
    return value;
}

int queue_empty(const Queue *q) {
    return q->size == 0;
}

void queue_free(Queue *q) {
    free(q->data);
    queue_init(q);
}
