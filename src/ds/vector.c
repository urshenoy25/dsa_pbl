#include "vector.h"
#include "../util.h"

#include <stdlib.h>

void vec_init(IntVec *v) {
    v->data = NULL;
    v->size = 0;
    v->capacity = 0;
}

void vec_push(IntVec *v, int value) {
    if (v->size == v->capacity) {
        v->capacity = v->capacity ? v->capacity * 2 : 4;
        v->data = xrealloc(v->data, sizeof(int) * v->capacity);
    }
    v->data[v->size++] = value;
}

int vec_contains(const IntVec *v, int value) {
    for (int i = 0; i < v->size; i++)
        if (v->data[i] == value) return 1;
    return 0;
}

void vec_clear(IntVec *v) {
    v->size = 0;
}

void vec_free(IntVec *v) {
    free(v->data);
    vec_init(v);
}
