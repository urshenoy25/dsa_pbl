/* vector.h - Dynamic array of ints (grows by doubling).
 * push: O(1) amortised, get: O(1). */
#ifndef VECTOR_H
#define VECTOR_H

typedef struct {
    int *data;
    int size;
    int capacity;
} IntVec;

void vec_init(IntVec *v);
void vec_push(IntVec *v, int value);
int  vec_contains(const IntVec *v, int value);   /* O(n) linear search */
void vec_clear(IntVec *v);                        /* size = 0, keeps memory */
void vec_free(IntVec *v);

#endif
