/* queue.h - FIFO queue of ints using a circular array that grows when full.
 * enqueue/dequeue: O(1) amortised. Used for breadth-first search. */
#ifndef QUEUE_H
#define QUEUE_H

typedef struct {
    int *data;
    int capacity;
    int front;   /* index of the first element */
    int size;
} Queue;

void queue_init(Queue *q);
void queue_push(Queue *q, int value);
int  queue_pop(Queue *q);          /* caller must check queue_empty first */
int  queue_empty(const Queue *q);
void queue_free(Queue *q);

#endif
