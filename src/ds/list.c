#include "list.h"
#include "../util.h"

#include <stdlib.h>

void list_init(List *l) {
    l->head = NULL;
    l->size = 0;
}

void list_push(List *l, int value) {
    ListNode *node = xmalloc(sizeof(ListNode));
    node->value = value;
    node->next = l->head;
    l->head = node;
    l->size++;
}

void list_free(List *l) {
    ListNode *cur = l->head;
    while (cur) {
        ListNode *next = cur->next;
        free(cur);
        cur = next;
    }
    list_init(l);
}
