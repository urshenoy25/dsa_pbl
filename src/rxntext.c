#include "rxntext.h"
#include "smiles.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void notes_init(ParseNotes *notes) {
    notes->items = NULL;
    notes->n = notes->cap = 0;
}

void notes_free(ParseNotes *notes) {
    free(notes->items);
    notes_init(notes);
}

int notes_error_count(const ParseNotes *notes) {
    int n = 0;
    for (int i = 0; i < notes->n; i++) n += !notes->items[i].warning;
    return n;
}

static void note_add(ParseNotes *notes, int line, int warning, const char *msg) {
    if (!notes) return;
    if (notes->n == notes->cap) {
        notes->cap = notes->cap ? notes->cap * 2 : 8;
        notes->items = xrealloc(notes->items, sizeof(ParseNote) * notes->cap);
    }
    notes->items[notes->n].line = line;
    notes->items[notes->n].warning = warning;
    copy_str(notes->items[notes->n].message, msg, sizeof(notes->items[0].message));
    notes->n++;
}

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}

/* Find character c, ignoring anything inside ( ) or [ ].
 * That is what keeps "[NH4+]" from being split on its '+'. */
static char *find_outside_brackets(char *s, char c) {
    int depth = 0;
    for (; *s; s++) {
        if (*s == '(' || *s == '[') depth++;
        else if (*s == ')' || *s == ']') depth -= (depth > 0);
        else if (*s == c && depth == 0) return s;
    }
    return NULL;
}

/* Find the "->" or ">>" that separates reactants from the product. */
static char *find_arrow(char *s, int *arrow_len) {
    int depth = 0;
    for (; *s; s++) {
        if (*s == '(' || *s == '[') depth++;
        else if (*s == ')' || *s == ']') depth -= (depth > 0);
        else if (depth == 0 && s[0] == '-' && s[1] == '>') {
            *arrow_len = 2;
            return s;
        } else if (depth == 0 && s[0] == '>' && s[1] == '>') {
            *arrow_len = 2;
            return s;
        }
    }
    return NULL;
}

/* Look the molecule up; create it if this is the first time we see it.
 * Returns -1 only when the text is empty. */
static int resolve(Graph *g, const char *text, int purchasable, double cost,
                   double hazard, int line, ParseNotes *notes) {
    if (!*text) return -1;

    int id = graph_find(g, text);
    if (id >= 0) {
        if (purchasable) {      /* a later "buy" line updates the price */
            g->mols[id].purchasable = 1;
            g->mols[id].cost = cost;
            g->mols[id].hazard = hazard;
        }
        return id;
    }

    if (smiles_looks_like(text)) {
        SmilesCheck check = smiles_check(text);
        if (!check.ok) {
            char msg[160];
            snprintf(msg, sizeof(msg), "'%.50s' looks like SMILES but %.80s", text,
                     check.message);
            note_add(notes, line, 1, msg);
        }
    }
    return graph_add_molecule(g, text, NULL, purchasable, cost, hazard);
}

/* "mol <name> [SMILES]" - introduce a molecule and give it a second name.
 * This is what keeps a SMILES string attached to a molecule when the
 * network is written out and read back in. */
static void parse_mol(Graph *g, char *rest, int line, ParseNotes *notes) {
    char *name = trim(rest);
    char *space = name;
    while (*space && !isspace((unsigned char)*space)) space++;

    char *alias = NULL;
    if (*space) {
        *space = '\0';
        alias = trim(space + 1);
    }
    if (!*name) {
        note_add(notes, line, 0, "'mol' needs a molecule name");
        return;
    }

    int id = resolve(g, name, 0, 0, 0, line, notes);
    if (alias && *alias) graph_add_alias(g, id, alias);
}

/* "buy <molecule> [cost] [hazard]". The molecule name may contain spaces,
 * so the two numbers are taken from the end only if they really are numbers. */
static void parse_buy(Graph *g, char *rest, int line, ParseNotes *notes) {
    double trailing[2];
    int found = 0;
    char *end = rest + strlen(rest);

    /* peel at most two numbers off the end, latest first */
    while (found < 2) {
        char *last = end;
        while (last > rest && !isspace((unsigned char)last[-1])) last--;
        if (last == rest) break;

        char *stop = NULL;
        double value = strtod(last, &stop);
        if (stop == last || *stop != '\0') break;   /* not a number: part of the name */

        trailing[found++] = value;
        end = last;
        while (end > rest && isspace((unsigned char)end[-1])) end--;
        *end = '\0';
    }

    /* "buy X 1.8 4.0" -> cost 1.8 hazard 4.0;  "buy X 1.8" -> cost 1.8 */
    double cost = 1.0, hazard = 0.0;
    if (found == 2) {
        cost = trailing[1];
        hazard = trailing[0];
    } else if (found == 1) {
        cost = trailing[0];
    }

    char *name = trim(rest);
    if (!*name) {
        note_add(notes, line, 0, "'buy' needs a molecule name");
        return;
    }
    resolve(g, name, 1, cost, hazard, line, notes);
}

/* Everything after '@' on the product side: "@ cost hazard". */
static void parse_costs(char *at, double *cost, double *hazard, int line,
                        ParseNotes *notes) {
    char *stop = NULL;
    *cost = strtod(at, &stop);
    if (stop == at) {
        note_add(notes, line, 1, "could not read the cost after '@', using 1.0");
        *cost = 1.0;
        return;
    }
    char *second = stop;
    *hazard = strtod(second, &stop);
    if (stop == second) *hazard = 1.0;
}

static int parse_reaction(Graph *g, char *line_text, int line, int auto_index,
                          ParseNotes *notes) {
    char label[NAME_LEN] = {0};
    char *body = line_text;

    /* "Name: A + B -> C" - only when the part before ':' is plainly a label,
     * never when it is SMILES such as "[CH3:1]" */
    char *colon = find_outside_brackets(body, ':');
    if (colon) {
        *colon = '\0';
        char *maybe = trim(body);
        if (*maybe && !strpbrk(maybe, "+=#>")) {
            copy_str(label, maybe, sizeof(label));
            body = colon + 1;
        } else {
            *colon = ':';     /* put it back, it belongs to the chemistry */
        }
    }

    int arrow_len = 0;
    char *arrow = find_arrow(body, &arrow_len);
    if (!arrow) {
        note_add(notes, line, 0, "no '->' in this line");
        return 0;
    }
    *arrow = '\0';
    char *left = trim(body);
    char *right = trim(arrow + arrow_len);

    double cost = 1.0, hazard = 1.0;
    char *at = find_outside_brackets(right, '@');
    if (at) {
        *at = '\0';
        parse_costs(at + 1, &cost, &hazard, line, notes);
        right = trim(right);
    }

    if (!*right) {
        note_add(notes, line, 0, "nothing on the right of '->'");
        return 0;
    }
    if (!*left) {
        note_add(notes, line, 0, "nothing on the left of '->'");
        return 0;
    }

    int reactants[MAX_REACTANTS];
    int n = 0;
    char *cursor = left;
    while (cursor) {
        char *plus = find_outside_brackets(cursor, '+');
        if (plus) *plus = '\0';
        char *token = trim(cursor);
        if (*token) {
            if (n == MAX_REACTANTS) {
                char msg[160];
                snprintf(msg, sizeof(msg), "more than %d reactants", MAX_REACTANTS);
                note_add(notes, line, 0, msg);
                return 0;
            }
            reactants[n++] = resolve(g, token, 0, 0, 0, line, notes);
        }
        cursor = plus ? plus + 1 : NULL;
    }

    if (n == 0) {
        note_add(notes, line, 0, "no reactants before '->'");
        return 0;
    }

    int product = resolve(g, right, 0, 0, 0, line, notes);
    if (product < 0) {
        note_add(notes, line, 0, "could not read the product");
        return 0;
    }

    if (!label[0]) snprintf(label, sizeof(label), "R%d", auto_index);
    if (graph_add_reaction(g, label, reactants, n, product, cost, hazard) < 0) {
        note_add(notes, line, 0, "reaction rejected by the graph");
        return 0;
    }
    return 1;
}

int rxntext_parse(Graph *g, const char *text, ParseNotes *notes) {
    size_t len = strlen(text);
    char *copy = xmalloc(len + 1);
    memcpy(copy, text, len + 1);

    int added = 0, line_no = 0;
    char *cursor = copy;
    while (cursor && *cursor) {
        char *nl = strchr(cursor, '\n');
        if (nl) *nl = '\0';
        line_no++;

        char *line = trim(cursor);
        if (*line && *line != '#') {
            if (strncmp(line, "buy", 3) == 0 && isspace((unsigned char)line[3]))
                parse_buy(g, line + 4, line_no, notes);
            else if (strncmp(line, "mol", 3) == 0 && isspace((unsigned char)line[3]))
                parse_mol(g, line + 4, line_no, notes);
            else
                added += parse_reaction(g, line, line_no, g->n_rxns + 1, notes);
        }
        cursor = nl ? nl + 1 : NULL;
    }

    free(copy);
    return added;
}

void rxntext_format(const Graph *g, StrBuf *out) {
    int aliased = 0;
    for (int m = 0; m < g->n_mols; m++)
        aliased += strcmp(g->mols[m].name, g->mols[m].smiles) != 0;

    if (aliased) {
        sb_add(out, "# Molecule names and their SMILES:  mol <name> <SMILES>\n");
        for (int m = 0; m < g->n_mols; m++) {
            if (strcmp(g->mols[m].name, g->mols[m].smiles) == 0) continue;
            sb_addf(out, "mol %s %s\n", g->mols[m].name, g->mols[m].smiles);
        }
        sb_add(out, "\n");
    }

    sb_add(out, "# Molecules you can buy:  buy <name or SMILES> <cost> <hazard>\n");
    for (int m = 0; m < g->n_mols; m++) {
        if (!g->mols[m].purchasable) continue;
        sb_addf(out, "buy %s %.2f %.2f\n", g->mols[m].name, g->mols[m].cost,
                g->mols[m].hazard);
    }

    sb_add(out, "\n# Reactions:  [name:] A + B -> C @ <cost> <hazard>\n");
    for (int r = 0; r < g->n_rxns; r++) {
        const Reaction *rx = &g->rxns[r];
        sb_addf(out, "%s: ", rx->name);
        for (int i = 0; i < rx->n_reactants; i++)
            sb_addf(out, "%s%s", i ? " + " : "", g->mols[rx->reactants[i]].name);
        sb_addf(out, " -> %s @ %.2f %.2f\n", g->mols[rx->product].name, rx->cost,
                rx->hazard);
    }
}
