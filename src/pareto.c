#include "pareto.h"
#include "ds/queue.h"
#include "ds/stack.h"
#include "ui.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>

#define EPS 1e-9
#define MAX_LABELS 200000   /* safety limit on total labels created */

/* One option for making a molecule. Labels are never deleted from the pool,
 * so parent ids always stay valid even after a label leaves its front. */
typedef struct {
    double cost, hazard;
    int mol;
    int rxn;                       /* -1 = bought */
    int parent[MAX_REACTANTS];     /* label id used for each reactant */
} Label;

typedef struct {
    Label *items;
    int size, capacity;
} LabelPool;

static int pool_add(LabelPool *p, const Label *l) {
    if (p->size == p->capacity) {
        p->capacity = p->capacity ? p->capacity * 2 : 64;
        p->items = xrealloc(p->items, sizeof(Label) * p->capacity);
    }
    p->items[p->size] = *l;
    return p->size++;
}

/* a is at least as good as b in both objectives */
static int covers(const Label *a, const Label *b) {
    return a->cost <= b->cost + EPS && a->hazard <= b->hazard + EPS;
}

/* Try to add a new label to a front. Returns 1 if the front changed. */
static int front_add(IntVec *front, LabelPool *pool, const Label *l) {
    for (int i = 0; i < front->size; i++)
        if (covers(&pool->items[front->data[i]], l)) return 0;   /* not better */

    /* drop the options that the new label beats */
    int kept = 0;
    for (int i = 0; i < front->size; i++)
        if (!covers(l, &pool->items[front->data[i]])) front->data[kept++] = front->data[i];
    front->size = kept;

    if (front->size >= MAX_FRONT) return 0;
    vec_push(front, pool_add(pool, l));
    return 1;
}

/* Turn one target label into a Plan by following parent labels (DFS).
 * If a molecule appears with several labels we keep the oldest (smallest id);
 * parents are always older than children, so the plan has no cycles. */
static void label_to_plan(const Graph *g, const LabelPool *pool, int label_id, Plan *plan) {
    int *best = xmalloc(sizeof(int) * g->n_mols);
    int *made_by = xmalloc(sizeof(int) * g->n_mols);
    char *seen = xcalloc(pool->size, 1);
    for (int m = 0; m < g->n_mols; m++) best[m] = -1;

    Stack st;
    stack_init(&st);
    stack_push(&st, label_id);
    while (!stack_empty(&st)) {
        int id = stack_pop(&st);
        if (seen[id]) continue;
        seen[id] = 1;
        const Label *l = &pool->items[id];
        if (best[l->mol] < 0 || id < best[l->mol]) best[l->mol] = id;
        if (l->rxn < 0) continue;
        for (int i = 0; i < g->rxns[l->rxn].n_reactants; i++) stack_push(&st, l->parent[i]);
    }

    for (int m = 0; m < g->n_mols; m++)
        made_by[m] = best[m] >= 0 ? pool->items[best[m]].rxn : -1;
    plan_init(plan);
    plan_build(g, pool->items[label_id].mol, made_by, plan);

    stack_free(&st);
    free(seen);
    free(made_by);
    free(best);
}

void pareto_solve(const Graph *g, int target, ParetoResult *res) {
    int n = g->n_mols;
    IntVec *front = xmalloc(sizeof(IntVec) * (n > 0 ? n : 1));
    char *in_queue = xcalloc(n, 1);
    LabelPool pool = {NULL, 0, 0};
    Queue q;
    queue_init(&q);

    for (int m = 0; m < n; m++) {
        vec_init(&front[m]);
        if (!g->mols[m].purchasable) continue;
        Label l = {g->mols[m].cost, g->mols[m].hazard, m, -1, {0}};
        front_add(&front[m], &pool, &l);
        queue_push(&q, m);
        in_queue[m] = 1;
    }

    while (!queue_empty(&q) && pool.size < MAX_LABELS) {
        int u = queue_pop(&q);
        in_queue[u] = 0;

        for (ListNode *e = g->uses[u].head; e; e = e->next) {
            const Reaction *r = &g->rxns[e->value];
            int k = r->n_reactants;
            int ready = 1;
            for (int i = 0; i < k; i++) {
                if (front[r->reactants[i]].size == 0) ready = 0;   /* AND rule */
                if (r->reactants[i] == r->product) ready = 0;      /* skip A + B -> A */
            }
            if (!ready) continue;

            /* try every combination of reactant options (like an odometer) */
            int idx[MAX_REACTANTS] = {0};
            int changed = 0;
            while (1) {
                Label l = {r->cost, r->hazard, r->product, e->value, {0}};
                for (int i = 0; i < k; i++) {
                    int id = front[r->reactants[i]].data[idx[i]];
                    l.parent[i] = id;
                    l.cost += pool.items[id].cost;
                    l.hazard += pool.items[id].hazard;
                }
                changed |= front_add(&front[r->product], &pool, &l);

                int i = k - 1;
                while (i >= 0 && ++idx[i] == front[r->reactants[i]].size) idx[i--] = 0;
                if (i < 0) break;
            }

            if (changed && !in_queue[r->product]) {
                queue_push(&q, r->product);
                in_queue[r->product] = 1;
            }
        }
    }

    /* sort the target's options by cost (insertion sort - the front is small) */
    IntVec *t = &front[target];
    for (int i = 1; i < t->size; i++) {
        int key = t->data[i];
        int j = i - 1;
        while (j >= 0 && pool.items[t->data[j]].cost > pool.items[key].cost) {
            t->data[j + 1] = t->data[j];
            j--;
        }
        t->data[j + 1] = key;
    }

    res->n = t->size;
    res->routes = xmalloc(sizeof(ParetoRoute) * (t->size > 0 ? t->size : 1));
    for (int i = 0; i < t->size; i++) {
        label_to_plan(g, &pool, t->data[i], &res->routes[i].plan);
        res->routes[i].cost = res->routes[i].plan.cost;
        res->routes[i].hazard = res->routes[i].plan.hazard;
    }

    for (int m = 0; m < n; m++) vec_free(&front[m]);
    free(front);
    free(in_queue);
    free(pool.items);
    queue_free(&q);
}

static const char *final_step_name(const Graph *g, const ParetoRoute *route) {
    const IntVec *s = &route->plan.steps;
    return s->size ? g->rxns[s->data[s->size - 1]].name : "(buy it)";
}

void pareto_print(const Graph *g, const ParetoResult *res) {
    ui_heading("Trade-off - Pareto front (cost vs. hazard)");
    ui_note("Routes where nothing else is both cheaper and greener.");

    if (res->n == 0) {
        printf("  ");
        ui_badge("NO ROUTE", UI_GREY);
        printf("\n");
        return;
    }

    printf("    %s%-5s %9s %9s %7s  %-10s %s%s\n", UI_GREY, "#", "Cost", "Hazard",
           "Steps", "", "Final reaction", UI_RESET);
    for (int i = 0; i < res->n; i++) {
        const char *note = "";
        const char *colour = "";
        if (i == 0) { note = "cheapest"; colour = UI_YELLOW; }
        if (i == res->n - 1 && res->n > 1) { note = "greenest"; colour = UI_GREEN; }
        ui_reveal();
        printf("    %-5d %9.2f %9.2f %7d  %s%-10s%s %s\n", i + 1, res->routes[i].cost,
               res->routes[i].hazard, res->routes[i].plan.steps.size, colour, note,
               UI_RESET, final_step_name(g, &res->routes[i]));
    }
}

void pareto_export_csv(const Graph *g, const ParetoResult *res, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) {
        fprintf(stderr, "Cannot write %s\n", filename);
        return;
    }
    fprintf(f, "route,cost,hazard,steps,final_reaction\n");
    for (int i = 0; i < res->n; i++)
        fprintf(f, "%d,%.4f,%.4f,%d,\"%s\"\n", i + 1, res->routes[i].cost,
                res->routes[i].hazard, res->routes[i].plan.steps.size,
                final_step_name(g, &res->routes[i]));
    fclose(f);
    printf("  [saved] %s\n", filename);
}

void pareto_free(ParetoResult *res) {
    for (int i = 0; i < res->n; i++) plan_free(&res->routes[i].plan);
    free(res->routes);
    res->routes = NULL;
    res->n = 0;
}
