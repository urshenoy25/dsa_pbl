#include "loader.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LINE_LEN 1024
#define MAX_FIELDS 16

/* Remove spaces, tabs and \r\n from both ends (in place). */
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}

/* Split one CSV line in place. Supports "quoted, fields" and "" escapes. */
static int split_csv(char *line, char **fields, int max_fields) {
    int n = 0;
    char *p = line;
    while (n < max_fields) {
        char *out = p;
        fields[n++] = out;
        int quoted = 0;
        if (*p == '"') {
            quoted = 1;
            p++;
        }
        while (*p) {
            if (quoted && *p == '"') {
                if (p[1] == '"') {         /* "" inside quotes means one " */
                    *out++ = '"';
                    p += 2;
                } else {
                    quoted = 0;
                    p++;
                }
                continue;
            }
            if (!quoted && *p == ',') break;
            *out++ = *p++;
        }
        int more = (*p == ',');
        *out = '\0';
        fields[n - 1] = trim(fields[n - 1]);
        if (!more) break;
        p++;
    }
    return n;
}

/* Read the next data line (skips blank and # lines). Returns 0 at end of file. */
static int next_line(FILE *f, char *buf, int *line_no) {
    while (fgets(buf, LINE_LEN, f)) {
        (*line_no)++;
        char *t = trim(buf);
        if (*t == '\0' || *t == '#') continue;
        memmove(buf, t, strlen(t) + 1);
        return 1;
    }
    return 0;
}

static int load_molecules(Graph *g, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "Cannot open %s\n", path);
        return -1;
    }

    char line[LINE_LEN];
    char *fields[MAX_FIELDS];
    int line_no = 0;
    next_line(f, line, &line_no);  /* header */

    while (next_line(f, line, &line_no)) {
        if (split_csv(line, fields, MAX_FIELDS) < 5) {
            fprintf(stderr, "%s:%d: expected 5 columns\n", path, line_no);
            fclose(f);
            return -1;
        }
        const char *name = fields[1][0] ? fields[1] : fields[0];
        graph_add_molecule(g, name, fields[0], atoi(fields[2]),
                           atof(fields[3]), atof(fields[4]));
    }
    fclose(f);
    return 0;
}

static int load_reactions(Graph *g, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "Cannot open %s\n", path);
        return -1;
    }

    char line[LINE_LEN];
    char *fields[MAX_FIELDS];
    int line_no = 0;
    next_line(f, line, &line_no);  /* header */

    while (next_line(f, line, &line_no)) {
        if (split_csv(line, fields, MAX_FIELDS) < 6) {
            fprintf(stderr, "%s:%d: expected at least 6 columns\n", path, line_no);
            fclose(f);
            return -1;
        }

        int product = graph_find(g, fields[3]);
        if (product < 0) {
            fprintf(stderr, "%s:%d: unknown product '%s'\n", path, line_no, fields[3]);
            fclose(f);
            return -1;
        }

        int reactants[MAX_REACTANTS];
        int n = 0;
        char *token = strtok(fields[2], ";");
        while (token) {
            token = trim(token);
            int id = graph_find(g, token);
            if (id < 0 || n == MAX_REACTANTS) {
                fprintf(stderr, "%s:%d: unknown reactant '%s' (or more than %d reactants)\n",
                        path, line_no, token, MAX_REACTANTS);
                fclose(f);
                return -1;
            }
            reactants[n++] = id;
            token = strtok(NULL, ";");
        }

        char name[NAME_LEN];
        snprintf(name, sizeof(name), "%.8s %.50s", fields[0], fields[1]);
        if (graph_add_reaction(g, name, reactants, n, product,
                               atof(fields[4]), atof(fields[5])) < 0) {
            fprintf(stderr, "%s:%d: invalid reaction\n", path, line_no);
            fclose(f);
            return -1;
        }
    }
    fclose(f);
    return 0;
}

int load_network(Graph *g, const char *molecules_csv, const char *reactions_csv) {
    if (load_molecules(g, molecules_csv) != 0) return -1;
    return load_reactions(g, reactions_csv);
}
