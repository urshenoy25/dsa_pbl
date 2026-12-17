/* rxntext.h - Read a whole reaction network from free text.
 *
 * This is the format menu option 4 uses, so you can type your own
 * chemistry instead of editing CSV files. Molecules may be written as a
 * name or as SMILES; anything not seen before is created automatically as
 * a non-purchasable intermediate.
 *
 *   # lines starting with # are comments
 *   mol Phenol Oc1ccccc1            give a molecule both a name and a SMILES
 *   buy Phenol 1.8 4.0              a molecule you can buy: cost, hazard
 *   buy Oc1ccccc1 1.8 4.0           the same thing written as SMILES
 *
 *   Phenol + CO2 -> Salicylic_Acid @ 1.8 1.2      cost 1.8, hazard 1.2
 *   Phenol + CO2 -> Salicylic_Acid                defaults to @ 1.0 1.0
 *   Kolbe: Phenol + CO2 -> Salicylic_Acid @ 1.8 1.2        named reaction
 *   Oc1ccccc1 + O=C=O >> O=C(O)c1ccccc1O          ">>" also works
 *
 * '+', '@' and '-' inside [ ] or ( ) belong to the SMILES and are not
 * treated as separators, so "[NH4+]" and "[C@H](C)O" parse correctly. */
#ifndef RXNTEXT_H
#define RXNTEXT_H

#include "graph.h"
#include "strbuf.h"

typedef struct {
    int line;              /* 1-based line number in the input */
    int warning;           /* 1 = accepted with a note, 0 = line was rejected */
    char message[160];
} ParseNote;

typedef struct {
    ParseNote *items;
    int n, cap;
} ParseNotes;

void notes_init(ParseNotes *notes);
void notes_free(ParseNotes *notes);
int  notes_error_count(const ParseNotes *notes);

/* Add everything in `text` to g. Returns the number of reactions added.
 * Bad lines are skipped and recorded in notes; the rest still load. */
int rxntext_parse(Graph *g, const char *text, ParseNotes *notes);

/* Write g back out in the same format, so a loaded network can be edited. */
void rxntext_format(const Graph *g, StrBuf *out);

#endif
