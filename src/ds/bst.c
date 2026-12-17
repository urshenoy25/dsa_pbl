#include "bst.h"
#include "../util.h"

#include <stdlib.h>

BstNode *bst_insert(BstNode *root, const char *key, int value) {
    if (!root) {
        BstNode *node = xmalloc(sizeof(BstNode));
        copy_str(node->key, key, sizeof(node->key));
        node->value = value;
        node->left = NULL;
        node->right = NULL;
        return node;
    }
    int cmp = compare_ignore_case(key, root->key);
    if (cmp < 0)
        root->left = bst_insert(root->left, key, value);
    else if (cmp > 0)
        root->right = bst_insert(root->right, key, value);
    else
        root->value = value;
    return root;
}

int bst_find(const BstNode *root, const char *key) {
    while (root) {
        int cmp = compare_ignore_case(key, root->key);
        if (cmp == 0) return root->value;
        root = (cmp < 0) ? root->left : root->right;
    }
    return -1;
}

void bst_inorder(const BstNode *root, IntVec *out) {
    if (!root) return;
    bst_inorder(root->left, out);
    vec_push(out, root->value);
    bst_inorder(root->right, out);
}

int bst_height(const BstNode *root) {
    if (!root) return 0;
    int l = bst_height(root->left);
    int r = bst_height(root->right);
    return 1 + (l > r ? l : r);
}

void bst_free(BstNode *root) {
    if (!root) return;
    bst_free(root->left);
    bst_free(root->right);
    free(root);
}
