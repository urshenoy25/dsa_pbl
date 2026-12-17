/* smiles.h - Light sanity check for SMILES strings.
 *
 * SMILES writes a molecule as text: "CC(=O)O" is acetic acid, "c1ccccc1"
 * is benzene. Fully understanding SMILES means building a real chemistry
 * toolkit, which is not what this project is about. What we do check is the
 * part that is pure data structures:
 *
 *   - ( ) and [ ] must be balanced and correctly nested   -> uses a Stack
 *   - ring-closure digits must come in pairs (c1ccccc1)   -> counters
 *   - only characters that can appear in SMILES are used
 *
 * That catches the typing mistakes a user actually makes, and it is the
 * textbook "balanced brackets" problem applied to real input. */
#ifndef SMILES_H
#define SMILES_H

typedef struct {
    int ok;
    int atoms;           /* rough atom count, for display */
    char message[96];    /* why it was rejected, empty when ok */
} SmilesCheck;

SmilesCheck smiles_check(const char *text);

/* 1 when the text is written like SMILES rather than like a plain name
 * ("CC(=O)O" yes, "Acetic_Acid" no). Used to decide whether to check it. */
int smiles_looks_like(const char *text);

#endif
