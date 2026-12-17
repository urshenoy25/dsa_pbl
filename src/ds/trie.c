#include "trie.h"
#include "../util.h"

#include <ctype.h>
#include <stdlib.h>

/* Map a character to a child slot, or -1 if it is not printable ASCII. */
static int slot_of(char c) {
    int ch = tolower((unsigned char)c);
    if (ch < 32 || ch > 126) return -1;
    return ch - 32;
}

TrieNode *trie_create(void) {
    TrieNode *node = xcalloc(1, sizeof(TrieNode));
    node->value = -1;
    return node;
}

void trie_insert(TrieNode *root, const char *word, int value) {
    TrieNode *cur = root;
    for (const char *p = word; *p; p++) {
        int s = slot_of(*p);
        if (s < 0) continue;
        if (!cur->child[s]) cur->child[s] = trie_create();
        cur = cur->child[s];
    }
    cur->value = value;
}

/* Walk down the trie following word; NULL if the path does not exist. */
static const TrieNode *walk(const TrieNode *root, const char *word) {
    const TrieNode *cur = root;
    for (const char *p = word; *p && cur; p++) {
        int s = slot_of(*p);
        if (s < 0) continue;
        cur = cur->child[s];
    }
    return cur;
}

int trie_find(const TrieNode *root, const char *word) {
    const TrieNode *node = walk(root, word);
    return node ? node->value : -1;
}

static void collect(const TrieNode *node, IntVec *out) {
    if (node->value >= 0) vec_push(out, node->value);
    for (int i = 0; i < TRIE_CHARS; i++)
        if (node->child[i]) collect(node->child[i], out);
}

void trie_with_prefix(const TrieNode *root, const char *prefix, IntVec *out) {
    const TrieNode *node = walk(root, prefix);
    if (node) collect(node, out);
}

void trie_free(TrieNode *root) {
    if (!root) return;
    for (int i = 0; i < TRIE_CHARS; i++) trie_free(root->child[i]);
    free(root);
}
