/**
 * @file csv_loader.c
 * @brief CSV dataset loader using HashMap for O(1) SMILES and name resolution.
 */
#include "csv_loader.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CSV_LINE_MAX    4096
#define CSV_MAX_FIELDS  16
#define CSV_FIELD_MAX   1024

/** Strip trailing CR/LF and surrounding ASCII whitespace in place. */
static void trim_inplace(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' ||
                       s[len - 1] == ' '  || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') {
        start++;
    }
    if (start > 0) {
        memmove(s, s + start, len - start + 1);
    }
}

/**
 * Parse a single CSV line into `fields` (handling RFC-4180 double quotes).
 * Returns number of parsed fields.
 */
static int parse_csv_line(const char *line,
                          char fields[CSV_MAX_FIELDS][CSV_FIELD_MAX],
                          int max_fields) {
    int n_fields = 0;
    const char *p = line;

    while (*p != '\0' && *p != '\r' && *p != '\n' && n_fields < max_fields) {
        int out = 0;
        int in_quotes = 0;

        if (*p == '"') {
            in_quotes = 1;
            p++;
        }

        while (*p != '\0') {
            if (in_quotes) {
                if (*p == '"') {
                    if (p[1] == '"') {
                        if (out < CSV_FIELD_MAX - 1) fields[n_fields][out++] = '"';
                        p += 2;
                    } else {
                        in_quotes = 0;
                        p++;
                    }
                } else {
                    if (out < CSV_FIELD_MAX - 1) fields[n_fields][out++] = *p;
                    p++;
                }
            } else {
                if (*p == ',' || *p == '\r' || *p == '\n') {
                    break;
                }
                if (out < CSV_FIELD_MAX - 1) fields[n_fields][out++] = *p;
                p++;
            }
        }

        fields[n_fields][out] = '\0';
        trim_inplace(fields[n_fields]);
        n_fields++;

        if (*p == ',') {
            p++;
            if ((*p == '\0' || *p == '\r' || *p == '\n') && n_fields < max_fields) {
                fields[n_fields][0] = '\0';
                n_fields++;
                break;
            }
        } else {
            break;
        }
    }

    return n_fields;
}

static int is_blank_line(const char *line) {
    for (const char *p = line; *p != '\0'; p++) {
        if (!isspace((unsigned char)*p)) return 0;
    }
    return 1;
}

int csv_load_molecules(const char *filepath, Hypergraph *hg, HashMap *map) {
    if (!filepath || !hg || !map) return -1;

    FILE *f = fopen(filepath, "r");
    if (!f) {
        fprintf(stderr, "[csv_loader] Cannot open molecules CSV: %s\n", filepath);
        return -1;
    }

    char line[CSV_LINE_MAX];
    char fields[CSV_MAX_FIELDS][CSV_FIELD_MAX];
    int header_skipped = 0;
    int count = 0;
    int line_no = 0;

    while (fgets(line, sizeof(line), f)) {
        line_no++;
        if (is_blank_line(line)) continue;

        if (!header_skipped) {
            header_skipped = 1;
            continue;
        }

        int nf = parse_csv_line(line, fields, CSV_MAX_FIELDS);
        if (nf < 5) {
            fprintf(stderr, "[csv_loader] %s:%d: expected 5 columns, got %d\n",
                    filepath, line_no, nf);
            fclose(f);
            return -1;
        }

        const char *smiles = fields[0];
        const char *name   = fields[1];
        int purchasable    = atoi(fields[2]);
        double buy_cost    = strtod(fields[3], NULL);
        double buy_hazard  = strtod(fields[4], NULL);

        int vid = hypergraph_add_vertex(hg, smiles, purchasable, buy_cost, buy_hazard);
        if (vid < 0) {
            fclose(f);
            return -1;
        }

        if (hash_map_put(map, smiles, vid) != 0) {
            fprintf(stderr, "[csv_loader] Failed to index SMILES '%s'\n", smiles);
            fclose(f);
            return -1;
        }
        if (name[0] != '\0' && hash_map_put(map, name, vid) != 0) {
            fprintf(stderr, "[csv_loader] Failed to index name '%s'\n", name);
            fclose(f);
            return -1;
        }
        count++;
    }

    fclose(f);
    return count;
}

int csv_load_reactions(const char *filepath, Hypergraph *hg, const HashMap *map) {
    if (!filepath || !hg || !map) return -1;

    FILE *f = fopen(filepath, "r");
    if (!f) {
        fprintf(stderr, "[csv_loader] Cannot open reactions CSV: %s\n", filepath);
        return -1;
    }

    char line[CSV_LINE_MAX];
    char fields[CSV_MAX_FIELDS][CSV_FIELD_MAX];
    int header_skipped = 0;
    int count = 0;
    int line_no = 0;

    while (fgets(line, sizeof(line), f)) {
        line_no++;
        if (is_blank_line(line)) continue;

        if (!header_skipped) {
            header_skipped = 1;
            continue;
        }

        int nf = parse_csv_line(line, fields, CSV_MAX_FIELDS);
        if (nf < 6) {
            fprintf(stderr, "[csv_loader] %s:%d: expected >=6 columns, got %d\n",
                    filepath, line_no, nf);
            fclose(f);
            return -1;
        }

        const char *rxn_id      = fields[0];
        const char *rxn_name    = fields[1];
        char       *react_str   = fields[2];
        const char *product_str = fields[3];
        double reaction_cost    = strtod(fields[4], NULL);
        double green_hazard     = strtod(fields[5], NULL);

        int product_id = hash_map_get(map, product_str);
        if (product_id < 0) {
            fprintf(stderr, "[csv_loader] %s:%d: unknown product '%s'\n",
                    filepath, line_no, product_str);
            fclose(f);
            return -1;
        }

        int reactant_ids[MAX_REACTANTS];
        int n_reactants = 0;

        /* Split semicolon-separated reactants and resolve each in O(1) */
        char *cursor = react_str;
        while (*cursor != '\0') {
            char *sep = strchr(cursor, ';');
            if (sep) *sep = '\0';

            trim_inplace(cursor);
            if (*cursor != '\0') {
                if (n_reactants >= MAX_REACTANTS) {
                    fprintf(stderr, "[csv_loader] %s:%d: too many reactants (>%d)\n",
                            filepath, line_no, MAX_REACTANTS);
                    fclose(f);
                    return -1;
                }
                int rid = hash_map_get(map, cursor);
                if (rid < 0) {
                    fprintf(stderr, "[csv_loader] %s:%d: unknown reactant '%s'\n",
                            filepath, line_no, cursor);
                    fclose(f);
                    return -1;
                }
                reactant_ids[n_reactants++] = rid;
            }

            if (!sep) break;
            cursor = sep + 1;
        }

        if (n_reactants == 0) {
            fprintf(stderr, "[csv_loader] %s:%d: reaction '%s' has no reactants\n",
                    filepath, line_no, rxn_id);
            fclose(f);
            return -1;
        }

        char edge_label[64];
        if (rxn_id[0] != '\0' && rxn_name[0] != '\0') {
            snprintf(edge_label, sizeof(edge_label), "%.15s:%.47s", rxn_id, rxn_name);
        } else {
            snprintf(edge_label, sizeof(edge_label), "%.63s",
                     rxn_name[0] != '\0' ? rxn_name : rxn_id);
        }

        if (hypergraph_add_edge(hg, reactant_ids, n_reactants, product_id,
                                reaction_cost, green_hazard, edge_label) < 0) {
            fclose(f);
            return -1;
        }
        count++;
    }

    fclose(f);
    return count;
}

int csv_load_network(const char *molecules_csv, const char *reactions_csv,
                     Hypergraph *hg, HashMap *map) {
    if (!molecules_csv || !reactions_csv || !hg || !map) return -1;

    hypergraph_init(hg);

    int n_mol = csv_load_molecules(molecules_csv, hg, map);
    if (n_mol < 0) return -1;

    int n_rxn = csv_load_reactions(reactions_csv, hg, map);
    if (n_rxn < 0) return -1;

    hypergraph_build_adjacency(hg);
    return 0;
}
