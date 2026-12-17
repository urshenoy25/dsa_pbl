#include "smiles.h"
#include "ds/stack.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Characters that may appear in the SMILES we accept. */
static int is_smiles_char(char c) {
    return isalnum((unsigned char)c) || strchr("()[]=#$:/\\@+-.%*", c) != NULL;
}

/* Outside [ ] a SMILES may only name atoms of the "organic subset":
 * B C N O P S F Cl Br I, or their lowercase aromatic forms. Chemical names
 * such as "1-(4-Isobutylphenyl)ethanol" use the same brackets and hyphens as
 * SMILES, so this letter test is what tells the two apart. */
static int only_organic_subset(const char *text) {
    int in_brackets = 0;
    for (const char *p = text; *p; p++) {
        if (*p == '[') { in_brackets++; continue; }
        if (*p == ']') { in_brackets -= (in_brackets > 0); continue; }
        if (in_brackets || !isalpha((unsigned char)*p)) continue;

        if ((*p == 'C' && p[1] == 'l') || (*p == 'B' && p[1] == 'r')) {
            p++;                                  /* two-letter element */
            continue;
        }
        if (!strchr("BCNOPSFIH", *p) && !strchr("bcnops", *p)) return 0;
    }
    return 1;
}

int smiles_looks_like(const char *text) {
    if (!text || !*text) return 0;
    int structural = 0;
    for (const char *p = text; *p; p++) {
        if (!is_smiles_char(*p)) return 0;       /* '_' or ',' means it is a name */
        if (strchr("()[]=#", *p)) structural = 1;
        if (islower((unsigned char)*p) && p > text && isalpha((unsigned char)p[-1]))
            structural = 1;                       /* aromatic run like "ccc" */
    }
    return structural && only_organic_subset(text);
}

static SmilesCheck fail(const char *why, int at) {
    SmilesCheck r;
    r.ok = 0;
    r.atoms = 0;
    snprintf(r.message, sizeof(r.message), "%s at position %d", why, at + 1);
    return r;
}

SmilesCheck smiles_check(const char *text) {
    SmilesCheck r;
    r.ok = 1;
    r.atoms = 0;
    r.message[0] = '\0';

    if (!text || !*text) return fail("empty formula", 0);

    Stack brackets;          /* holds the opening characters still waiting */
    stack_init(&brackets);
    int ring[10] = {0};      /* how many times each ring digit was seen */
    int in_atom = 0;         /* inside [ ... ] */

    for (int i = 0; text[i]; i++) {
        char c = text[i];

        if (!is_smiles_char(c)) {
            stack_free(&brackets);
            return fail("character is not valid in SMILES", i);
        }

        if (c == '(' || c == '[') {
            if (c == '[' && in_atom) {
                stack_free(&brackets);
                return fail("'[' inside another '['", i);
            }
            if (c == '[') {
                in_atom = 1;
                r.atoms++;      /* a whole [ ... ] group is a single atom */
            }
            stack_push(&brackets, c);
        } else if (c == ')' || c == ']') {
            char want = (c == ')') ? '(' : '[';
            if (stack_empty(&brackets)) {
                stack_free(&brackets);
                return fail(c == ')' ? "')' with no matching '('" : "']' with no matching '['", i);
            }
            if (stack_pop(&brackets) != want) {
                stack_free(&brackets);
                return fail("brackets closed in the wrong order", i);
            }
            if (c == ']') in_atom = 0;
        } else if (isdigit((unsigned char)c) && !in_atom) {
            ring[c - '0']++;          /* ring opens on first use, closes on second */
        } else if (isalpha((unsigned char)c) && !in_atom) {
            /* a new atom starts on an uppercase letter, or a lowercase
             * aromatic atom that does not continue the previous one */
            if (isupper((unsigned char)c) || !isalpha((unsigned char)text[i - 1])) r.atoms++;
        }
    }

    if (in_atom || !stack_empty(&brackets)) {
        int opens = brackets.items.size;
        stack_free(&brackets);
        snprintf(r.message, sizeof(r.message), "%d bracket%s never closed", opens,
                 opens == 1 ? "" : "s");
        r.ok = 0;
        r.atoms = 0;
        return r;
    }
    stack_free(&brackets);

    for (int d = 0; d < 10; d++) {
        if (ring[d] % 2 == 0) continue;
        snprintf(r.message, sizeof(r.message),
                 "ring bond %d is opened but never closed", d);
        r.ok = 0;
        r.atoms = 0;
        return r;
    }

    if (r.atoms == 0) {
        r.ok = 0;
        snprintf(r.message, sizeof(r.message), "no atoms found");
    }
    return r;
}
