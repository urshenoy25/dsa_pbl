#include "stack.h"

void stack_init(Stack *s) {
    vec_init(&s->items);
}

void stack_push(Stack *s, int value) {
    vec_push(&s->items, value);
}

int stack_pop(Stack *s) {
    return s->items.data[--s->items.size];
}

int stack_empty(const Stack *s) {
    return s->items.size == 0;
}

void stack_free(Stack *s) {
    vec_free(&s->items);
}
