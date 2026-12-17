/* trie.h - Prefix tree (trie) over printable ASCII, case-insensitive.
 * insert/search: O(length of word). Used for "search molecules by prefix",
 * e.g. typing "ibu" finds Ibuprofen, Ibuprofen_Nitrile and Ibuprofen_Oxime. */
#ifndef TRIE_H
#define TRIE_H

#include "vector.h"

#define TRIE_CHARS 95   /* printable ASCII ' ' (32) to '~' (126) */

typedef struct TrieNode {
    struct TrieNode *child[TRIE_CHARS];
    int value;          /* id stored at the end of a word, -1 if none */
} TrieNode;

TrieNode *trie_create(void);
void      trie_insert(TrieNode *root, const char *word, int value);
int       trie_find(const TrieNode *root, const char *word);               /* -1 if missing */
void      trie_with_prefix(const TrieNode *root, const char *prefix, IntVec *out);
void      trie_free(TrieNode *root);

#endif
