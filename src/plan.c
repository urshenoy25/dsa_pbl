#include "plan.h"
#include "ds/stack.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>

void plan_init(Plan *p) {
    vec_init(&p->steps);
    p->cost = 0.0;
    p->hazard = 0.0;
}

void plan_free(Plan *p) {
    vec_free(&p->steps);
}

void plan_build(const Graph *g, int target, const int *made_by, Plan *p) {
    char *seen = xcalloc(g->n_mols, 1);
    Stack st;
    stack_init(&st);
    vec_clear(&p->steps);
    p->cost = 0.0;
    p->hazard = 0.0;

    /* A value m >= 0 on the stack means "expand m";
     * a value -(m+1) means "all of m's reactants are done, emit m". */
    stack_push(&st, target);
    while (!stack_empty(&st)) {
        int x = stack_pop(&st);

        if (x < 0) {
            int m = -x - 1;
            int r = made_by[m];
            if (r >= 0) {
                vec_push(&p->steps, r);
                p->cost += g->rxns[r].cost;
                p->hazard += g->rxns[r].hazard;
            } else {
                p->cost += g->mols[m].cost;
                p->hazard += g->mols[m].hazard;
            }
            continue;
        }

        if (seen[x]) continue;     /* shared intermediate: count it only once */
        seen[x] = 1;
        stack_push(&st, -(x + 1));

        int r = made_by[x];
        if (r < 0) continue;
        for (int i = 0; i < g->rxns[r].n_reactants; i++) {
            int reactant = g->rxns[r].reactants[i];
            if (!seen[reactant]) stack_push(&st, reactant);
        }
    }

    stack_free(&st);
    free(seen);
}

void plan_print(const Graph *g, const Plan *p) {
    if (p->steps.size == 0) {
        printf("    %s(nothing to do - the target can be bought)%s\n", UI_GREY, UI_RESET);
        return;
    }
    for (int i = 0; i < p->steps.size; i++) {
        ui_reveal();
        printf("    %s%d.%s ", UI_CYAN, i + 1, UI_RESET);
        graph_print_reaction(g, p->steps.data[i]);
    }
}

/* Print text inside a DOT "..." label, escaping " and \ */
static void dot_text(FILE *f, const char *s) {
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') fputc('\\', f);
        fputc(*s, f);
    }
}

void export_dot(const Graph *g, const IntVec *reactions, int target,
                const char *makeable, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) {
        fprintf(stderr, "Cannot write %s\n", filename);
        return;
    }

    char *used = xcalloc(g->n_mols, 1);
    for (int i = 0; i < reactions->size; i++) {
        const Reaction *r = &g->rxns[reactions->data[i]];
        used[r->product] = 1;
        for (int j = 0; j < r->n_reactants; j++) used[r->reactants[j]] = 1;
    }
    used[target] = 1;

    fprintf(f, "digraph Synthesis {\n  rankdir=LR;\n  node [fontname=\"Helvetica\"];\n");

    for (int m = 0; m < g->n_mols; m++) {
        if (!used[m]) continue;
        const char *color = "lightyellow";
        if (g->mols[m].purchasable) color = "lightgreen";
        if (m == target) color = "gold";
        if (makeable && !makeable[m]) color = "salmon";
        fprintf(f, "  m%d [label=\"", m);
        dot_text(f, g->mols[m].name);
        fprintf(f, "\", shape=ellipse, style=filled, fillcolor=%s];\n", color);
    }

    for (int i = 0; i < reactions->size; i++) {
        int id = reactions->data[i];
        const Reaction *r = &g->rxns[id];
        fprintf(f, "  r%d [label=\"", id);
        dot_text(f, r->name);
        fprintf(f, "\\ncost %.1f, hazard %.1f\", shape=box, style=filled, fillcolor=lightblue];\n",
                r->cost, r->hazard);
        for (int j = 0; j < r->n_reactants; j++) {
            int m = r->reactants[j];
            if (makeable && !makeable[m])
                fprintf(f, "  m%d -> r%d [color=red, style=dashed, label=\"missing\"];\n", m, id);
            else
                fprintf(f, "  m%d -> r%d;\n", m, id);
        }
        fprintf(f, "  r%d -> m%d;\n", id, r->product);
    }

    fprintf(f, "}\n");
    fclose(f);
    free(used);
    printf("  [saved] %s\n", filename);
}
