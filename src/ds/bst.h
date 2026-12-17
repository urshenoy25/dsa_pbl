/* bst.h - Binary search tree keyed by name (case-insensitive).
 * insert/find: O(log n) on average, O(n) worst case.
 * An in-order traversal visits the names in alphabetical order,
 * which is how the molecule catalogue is listed. */
#ifndef BST_H
#define BST_H

#include "vector.h"

typedef struct BstNode {
    char key[64];
    int value;
    struct BstNode *left;
    struct BstNode *right;
} BstNode;

BstNode *bst_insert(BstNode *root, const char *key, int value);  /* returns new root */
int      bst_find(const BstNode *root, const char *key);         /* -1 if missing */
void     bst_inorder(const BstNode *root, IntVec *out);          /* values in key order */
int      bst_height(const BstNode *root);
void     bst_free(BstNode *root);

#endif
