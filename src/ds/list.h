/* list.h - Singly linked list of ints.
 * Used for the graph's adjacency lists. push (at head): O(1). */
#ifndef LIST_H
#define LIST_H

typedef struct ListNode {
    int value;
    struct ListNode *next;
} ListNode;

typedef struct {
    ListNode *head;
    int size;
} List;

void list_init(List *l);
void list_push(List *l, int value);
void list_free(List *l);

#endif
