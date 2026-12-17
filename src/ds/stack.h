/* stack.h - LIFO stack of ints, built on top of IntVec.
 * push/pop: O(1). Used for iterative depth-first search. */
#ifndef STACK_H
#define STACK_H

#include "vector.h"

typedef struct {
    IntVec items;
} Stack;

void stack_init(Stack *s);
void stack_push(Stack *s, int value);
int  stack_pop(Stack *s);          /* caller must check stack_empty first */
int  stack_empty(const Stack *s);
void stack_free(Stack *s);

#endif
