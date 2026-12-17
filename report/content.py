"""The written content of the report."""
import os

from build import (SHOTS, bullets, caption, code, h1, h2, h3, image, p, para,
                   run, table)


def S(name):
    return os.path.join(SHOTS, name)


ABSTRACT = [
    "Planning how to manufacture a target molecule from commercially available "
    "starting materials is called retrosynthesis, and it is one of the standard "
    "hard problems in computational chemistry. Modelled as a search problem it "
    "looks like a classical shortest-path question over a network of reactions, "
    "and the obvious tool is Dijkstra's algorithm. This project shows that the "
    "obvious tool is wrong. A chemical reaction consumes all of its reactants "
    "simultaneously, whereas a path through a graph arrives at a vertex from a "
    "single predecessor. Existing work in reaction-network search either "
    "flattens each multi-reactant reaction into independent edges, which "
    "silently discards that constraint, or relies on heavyweight domain "
    "toolkits. The objective of this work is to quantify the error introduced "
    "by flattening, and to implement a correct alternative of the same "
    "asymptotic cost using data structures built from first principles.",

    "The reaction network is modelled as a directed B-hypergraph in which each "
    "molecule is a vertex and each reaction is a hyperedge joining a set of "
    "reactants to one product. Three solvers run over the identical structure: "
    "a flattened Dijkstra baseline, a shortest B-hyperpath search (B-Path) that "
    "gates each reaction behind a counter of unfinalised reactants, and a "
    "two-objective Pareto search that keeps a non-dominated front of "
    "(cost, hazard) options at every molecule. Nine data structures were "
    "implemented from scratch in portable C11 with no external libraries: a "
    "dynamic array, a singly linked list, a stack, a circular queue, a binary "
    "min-heap, a chained hash map, a binary search tree, a trie and a "
    "union-find structure. The system comprises roughly 3,270 lines of C "
    "across 24 modules, builds with both GNU Make and CMake, and runs "
    "identically on Linux, Windows and macOS. A curated dataset of 49 "
    "molecules and 34 reactions covering aspirin, paracetamol, ibuprofen and "
    "lidocaine is supplied, and users may also type their own reactions, as "
    "chemical names or as SMILES strings, directly into the terminal interface.",

    "Measured over randomly generated networks of up to 50,000 molecules and "
    "77,899 reactions, between 90% and 100% of the routes returned by flattened "
    "Dijkstra are unusable: 40-43% invoke a reactant that can never be obtained, "
    "and a further 50-57% omit the steps that produce their own reactants and "
    "therefore understate the cost. At the largest network size not a single "
    "Dijkstra answer was usable as returned. B-Path produced no defective route "
    "at any size while running approximately 30% faster in wall-clock terms, "
    "because its AND-gate rejects reactions before they are relaxed; both "
    "algorithms are O((V + R) log V). Representing the network with adjacency "
    "lists rather than an incidence matrix reduced memory from 3.6 GB to 5.7 MB "
    "at the largest size. On the curated dataset the baseline is trapped by a "
    "deliberately cheap aspirin reaction requiring an unavailable catalyst, "
    "while B-Path returns a valid two-step plan costing 6.60. Deduplicating "
    "shared intermediates lowered the cost of a convergent target from 36.20 to "
    "24.30, a 32.9% reduction, and the Pareto search exposed six distinct "
    "aspirin routes spanning cost 6.60 at hazard 17.70 to cost 19.80 at hazard 2.40.",

    "The work demonstrates that correctness in reaction-network search is not "
    "purchased at the price of asymptotic performance: the right data structure "
    "for the problem is a hypergraph, and the correct algorithm over it costs "
    "no more than the incorrect one over a flattened graph. Validation "
    "comprises 84 automated unit checks and five hand-constructed boundary "
    "scenarios, each isolating one failure mode, with the whole system verified "
    "clean under undefined-behaviour sanitizers and heap checking. Future work "
    "includes self-balancing the search tree, replacing the fixed-width trie "
    "nodes for larger chemical databases, lifting the bound on the Pareto front "
    "size, and incorporating reaction yield as a third objective alongside cost "
    "and hazard.",
]


def chapter1():
    x = h1("Introduction", 1)

    x += h2("1.1  The problem")
    x += p("A pharmaceutical chemist asked to manufacture a molecule such as "
           "aspirin cannot simply order it in bulk. The molecule has to be "
           "constructed from simpler chemicals that are commercially "
           "available, through a sequence of chemical reactions. Reasoning "
           "backwards from the desired target towards purchasable starting "
           "materials is known as retrosynthesis.")
    x += p("There is rarely a single answer. In the dataset used by this "
           "project, aspirin can be produced in at least six chemically "
           "distinct ways. These routes differ in two quantities that a "
           "manufacturer cares about: the economic cost of the reagents and "
           "of running each step, and the environmental hazard arising from "
           "solvent toxicity and waste. The two usually pull in opposite "
           "directions. The cheapest route to aspirin uses acetic anhydride, "
           "which is inexpensive and corrosive; the cleanest route uses an "
           "enzyme, which is gentle and expensive. A planner that reports "
           "only 'the cheapest route' conceals that choice from the chemist.")
    x += p("The software therefore answers three questions. First, can this "
           "molecule be produced at all from the available starting "
           "materials? Second, if so, what is the cheapest way, and what "
           "does it genuinely cost? Third, what are the remaining sensible "
           "trade-offs between cost and environmental hazard?")

    x += h2("1.2  Why this is a data structures problem")
    x += p("Translating the chemistry into computing terms, each molecule "
           "becomes a vertex, each reaction becomes a connection from a set "
           "of molecules to one molecule, the question 'can X be made?' "
           "becomes a reachability query, and 'what is the cheapest way?' "
           "becomes a shortest-path query. The problem therefore appears to "
           "be an ordinary graph problem, and the standard tool for "
           "cheapest-path problems is Dijkstra's algorithm. That appearance "
           "is precisely the trap this project exposes.")

    x += h2("1.3  The central difficulty")
    x += p("In an ordinary directed graph an edge joins one vertex to one "
           "vertex, so a vertex is reached from a single predecessor. Every "
           "classical shortest-path algorithm is built on that assumption. A "
           "chemical reaction does not behave that way:")
    x += code("Salicylic acid  +  Acetic anhydride   ->   Aspirin")
    x += p("Both reactants are required simultaneously. Possessing only "
           "salicylic acid achieves nothing. This is a logical AND over "
           "several predecessors, and an ordinary edge cannot express it. "
           "The usual workaround is flattening: the reaction above is "
           "replaced by two independent edges, one from each reactant to the "
           "product. Dijkstra then runs without modification, and is also "
           "now incorrect, because arriving along either edge alone is "
           "treated as success.")
    x += image(S("fig_concept.png"), 6.3,
               "Figure 1.1  An ordinary edge cannot express a chemical "
               "reaction. The hyperedge on the right carries the AND "
               "condition that the whole project depends on.")
    x += p("The structure that can express the constraint is a directed "
           "hypergraph, in which a single connection, called a hyperedge, "
           "joins an entire set of vertices to one vertex. The correct "
           "search over such a structure is a shortest B-hyperpath search, "
           "referred to throughout this report as B-Path.")

    x += h2("1.4  The two ways flattening fails")
    x += p("The project distinguishes two distinct failure modes, because "
           "they have different causes and different consequences.")
    x += bullets([
        "**Impossible routes.  **Dijkstra reaches the product through one "
        "reactant and never inspects the others. The curated dataset "
        "contains a reaction, R07, that converts salicylic acid into "
        "aspirin in a single inexpensive step but also requires a "
        "restricted catalyst that cannot be purchased or synthesised. "
        "Dijkstra selects it because it is cheap. A chemist handed that "
        "plan cannot execute it.",
        "**Incomplete routes.  **Even when every reactant is obtainable, a "
        "path is a chain of single steps. It cannot describe two branches "
        "of a synthesis that are prepared separately and then combined. "
        "The answer consequently omits the steps that produce its own "
        "ingredients, and the quoted cost is too low.",
    ])
    x += p("Measured across random networks of up to 50,000 molecules, these "
           "two failures together account for 90% to 100% of everything the "
           "flattened baseline returns. At the largest size tested, not one "
           "of its routes was usable as returned. B-Path produces neither "
           "kind of defect.")

    x += h2("1.5  Objectives")
    x += bullets([
        "Model a chemical reaction network as a directed B-hypergraph that "
        "preserves the multi-reactant AND constraint.",
        "Implement a flattened Dijkstra baseline and quantify, rather than "
        "merely assert, the rate at which it returns unusable routes.",
        "Implement a shortest B-hyperpath search that is provably correct "
        "with respect to the AND constraint, within the same "
        "O((V + R) log V) time bound as the baseline.",
        "Extend the search to two objectives and report the complete Pareto "
        "front of cost against environmental hazard.",
        "Implement every supporting data structure from first principles in "
        "portable C11, with no external libraries, and justify each choice "
        "against the naive alternative.",
        "Validate correctness through automated unit tests and "
        "hand-constructed boundary scenarios, and measure runtime and "
        "memory behaviour at scale.",
    ])
    return x


def chapter2():
    x = h1("Solution Design", 2)

    x += h2("2.1  System architecture")
    x += p("The system is organised into four layers, each depending only on "
           "the layers above it. No lower layer ever calls upward. The data "
           "structures know nothing about chemistry; the model knows nothing "
           "about the solvers; and the solvers know nothing about how their "
           "results will be presented.")
    x += image(S("fig_pipeline.png"), 5.5,
               "Figure 2.1  System architecture and data flow, from input "
               "through the hypergraph model to the three solvers and the "
               "generated output files.")
    x += p("This separation has a practical consequence that was tested "
           "during development: the presentation layer was rewritten "
           "completely without a single change to any solver, because every "
           "solver returns a plain result structure and has no knowledge of "
           "how it will be displayed.")

    x += h2("2.2  The hypergraph model")
    x += p("A hyperedge of the kind used here is a B-arc: it has a tail, "
           "which is the set of reactants, and a head, which is the single "
           "product. The graph structure is held as follows.")
    x += code("""typedef struct {
    Molecule *mols;   int n_mols, cap_mols;   /* vertices  */
    Reaction *rxns;   int n_rxns, cap_rxns;   /* hyperedges */
    List *uses;    /* uses[m]  = reactions that CONSUME m  (forward star)  */
    List *makes;   /* makes[m] = reactions that PRODUCE m  (backward star) */
    HashMap index; /* name or SMILES -> molecule id                        */
} Graph;""")
    x += p("Two adjacency lists are maintained because they answer opposite "
           "questions. uses[m] lists the reactions that consume molecule m "
           "and drives the inner loop of every solver; makes[m] lists the "
           "reactions that produce it and supports inspection and route "
           "reconstruction. Molecules and reactions are referred to "
           "throughout by integer identifier, which is an array index, so "
           "dereferencing one is a single memory access and every "
           "per-molecule working array in the solvers is a plain array "
           "indexed identically.")
    x += h3("Searching forwards rather than backwards")
    x += p("The problem is called retrosynthesis, so searching backwards "
           "from the target appears natural, and it is how a chemist "
           "reasons. The implementation nevertheless searches forwards from "
           "the purchasable set, because the AND constraint is far cheaper "
           "to enforce in that direction. Going forwards, a reaction becomes "
           "available exactly when a counter of unfinalised reactants "
           "reaches zero, an O(1) test. Going backwards, expanding a "
           "reaction produces several sub-goals that must all be satisfied "
           "and whose solutions may share intermediates, which requires "
           "managing a set of open goals rather than a simple frontier. The "
           "backward view returns at the end, when the plan is reconstructed "
           "from the target by following the chosen producing reaction of "
           "each molecule.")

    x += h2("2.3  Data structures: selection and justification")
    x += p("Nine data structures were implemented from first principles. "
           "Each is used in a genuine role within the program rather than "
           "being included for its own sake; the table states what each one "
           "buys over the naive alternative.")
    x += table([
        ["Structure", "Where it is used", "Complexity", "Why not the naive option"],
        ["Dynamic array\n(vector.c)", "Plan steps, Dijkstra route, Pareto fronts",
         "push O(1) amortised", "Growth by doubling keeps n pushes at O(n); "
         "growing by a constant would cost O(n²)"],
        ["Linked list\n(list.c)", "The two adjacency lists of the hypergraph",
         "push O(1)", "An incidence matrix needs O(V·R) memory: 3.6 GB "
         "against 5.7 MB at 50,000 molecules"],
        ["Stack\n(stack.c)", "Iterative post-order DFS when building a plan; "
         "bracket matching in SMILES", "push/pop O(1)",
         "Recursion risks stack overflow on deep networks; a bracket counter "
         "cannot detect wrongly interleaved brackets"],
        ["Circular queue\n(queue.c)", "BFS reachability; Pareto worklist",
         "push/pop O(1) amortised", "A non-circular queue either leaks space "
         "permanently or makes pop O(n) by shifting"],
        ["Binary min-heap\n(heap.c)", "Frontier of Dijkstra and of B-Path",
         "push/pop O(log n)", "Scanning an array for the minimum is O(V) per "
         "step, giving O(V²) overall instead of O((V+R) log V)"],
        ["Hash map, chained\n(hashmap.c)", "Molecule lookup by name or SMILES",
         "get/put O(1) average", "Linear search makes loading "
         "O(reactions × molecules) and slows every interactive lookup"],
        ["Binary search tree\n(bst.c)", "Alphabetical molecule listing",
         "insert/find O(log n) average", "In-order traversal yields sorted "
         "order as a property of the structure, with no separate sort step"],
        ["Trie\n(trie.c)", "Prefix search; 'did you mean' suggestions",
         "O(length of word)", "Comparing against every name costs "
         "O(molecules × length); the trie never inspects non-matches"],
        ["Union-Find\n(dsu.c)", "Counting independent reaction families",
         "~O(1), inverse Ackermann", "Incremental: components form as the "
         "file is read, with no second pass and no visited array"],
    ], [1500, 2250, 1500, 3650],
        "Table 2.1  The nine data structures, their role in the system, and "
        "the cost avoided by using them.")

    x += h3("Avoiding decrease-key")
    x += p("A textbook Dijkstra implementation lowers the priority of a "
           "vertex already present in the heap. That requires an auxiliary "
           "array mapping each vertex to its position in the heap, "
           "maintained on every swap, together with a decrease-key "
           "operation; in practice it roughly doubles the size of the heap "
           "module. This implementation instead uses lazy deletion: the "
           "vertex is pushed a second time at its lower cost, and any stale "
           "copy is discarded when it emerges.")
    x += code("""int u = heap_pop(&heap).value;
if (done[u]) continue;        /* a stale copy - ignore it */
done[u] = 1;""")
    x += p("The heap may then hold up to R items rather than V, so a pop "
           "costs O(log R) rather than O(log V); since R is below V², "
           "log R is below 2 log V and the overall bound O((V + R) log V) is "
           "unchanged. The heap module remains 62 lines, and the done[] "
           "array that the technique depends on was required in any case as "
           "the cycle guard.")

    x += h2("2.4  Algorithms")
    x += h3("Baseline: flattened Dijkstra")
    x += p("Each reaction is treated as a set of ordinary edges, one per "
           "reactant, each weighted with the reaction cost. The flattening "
           "is never materialised; it is implicit in an inner loop that "
           "relaxes the product without examining the remaining reactants.")
    x += code("""for each molecule m:                 dist[m] = INF
for each purchasable m:             dist[m] = price(m);  heap_push(dist[m], m)

while heap not empty:
    u = heap_pop()
    if done[u]: continue             /* stale copy from lazy deletion */
    done[u] = 1
    if u == target: break
    for each reaction r in uses[u]:
        d = dist[u] + r.cost         /* the other reactants are ignored */
        if d < dist[r.product]:
            dist[r.product] = d;  record r;  heap_push(d, r.product)""")
    x += p("The single line d = dist[u] + r.cost is the entire defect. It "
           "charges for one reactant, obtains the co-reactants without "
           "payment, and does not verify that they exist.")

    x += h3("Proposed: B-Path shortest hyperpath search")
    x += p("B-Path retains the shape of Dijkstra but permits a reaction to "
           "fire only once all of its reactants have been finalised, and "
           "charges for all of them. Each reaction carries a counter of "
           "reactants not yet finalised; finalising a molecule decrements "
           "the counter of every reaction that consumes it.")
    x += code("""for each reaction r in uses[u]:
    if --need[r] > 0: continue           /* THE AND CONDITION */

    double c = r.cost;
    for each reactant m of r:
        c += cost[m];                    /* pay for all of them */

    if (!done[r.product] && c < cost[r.product]) {
        cost[r.product] = c;  made_by[r.product] = r;
        heap_push(c, r.product);
    }""")
    x += p("A counter reaches zero exactly once, at the moment its final "
           "reactant is finalised. Because the heap finalises molecules in "
           "increasing order of cost, every reactant cost is already final "
           "when it is read, so c is correct the first time it is computed. "
           "This is the argument that establishes Dijkstra's correctness, "
           "lifted to sets of predecessors. The done[] array additionally "
           "serves as the cycle guard, so reversible reaction pairs such as "
           "A to B and B to A cannot cause non-termination.")

    x += h3("Innovation: Pareto front search")
    x += p("Collapsing cost and hazard into a single weighted score forces a "
           "weighting on the chemist before any option has been seen, and "
           "different weightings select different winners. Instead, each "
           "molecule keeps a front of non-dominated (cost, hazard) options "
           "called labels. Route A dominates route B when A is at least as "
           "good in both objectives. When a reaction fires, every "
           "combination of one label per reactant is enumerated, dominated "
           "labels are discarded, and if the product's front changed the "
           "product is returned to a worklist queue. This is a "
           "label-correcting search rather than a label-setting one, because "
           "with two objectives there is no single cheapest vertex to "
           "finalise and a molecule may acquire a better option long after "
           "it was first reached.")
    x += p("Every label is appended to a pool that only grows; fronts hold "
           "indices into that pool. This matters because a label can be "
           "displaced from a front by a better one while routes already "
           "referring to it must still be reconstructable. An earlier "
           "version of the solver reused slots and could rebuild the wrong "
           "route; keeping the pool immutable removes that class of defect "
           "entirely.")

    x += h2("2.5  Flow chart and its description")
    x += p("Figure 2.1 above is the system flow chart. Execution proceeds "
           "as follows. The network is read either from the two CSV files in "
           "the data directory or from free text typed by the user; both "
           "paths construct the identical Graph structure, so everything "
           "downstream is unaffected by the origin of the data. During "
           "loading, every molecule name and SMILES string is resolved "
           "through the hash map, and SMILES strings are checked for "
           "balanced brackets using the stack. Once the graph is built, a "
           "breadth-first search with the queue computes which molecules are "
           "genuinely obtainable under the AND constraint, and union-find "
           "counts the independent reaction families.")
    x += p("The user then supplies a target. All three solvers run over the "
           "same graph. The baseline produces a route and a verdict; B-Path "
           "produces a plan; the Pareto search produces a set of plans. Each "
           "result is converted into a synthesis plan by an iterative "
           "post-order depth-first search that visits each molecule once, so "
           "a shared intermediate is paid for exactly once. Finally the "
           "plans are printed, exported as Graphviz .dot files and written "
           "as .csv files for plotting.")
    return x


def chapter3():
    x = h1("Implementation Details", 3)

    x += h2("3.1  Implementation approach")
    x += p("The system is written in C11 with no compiler extensions and no "
           "external libraries. It comprises approximately 3,270 lines "
           "across 24 modules, and builds with GNU Make or with CMake. The "
           "guiding principle throughout was that the simplest "
           "implementation that is correct should be preferred, and that "
           "where two approaches share a complexity class the shorter one "
           "wins.")
    x += table([
        ["Module", "Lines", "Responsibility"],
        ["ds/stack.c, ds/list.c, ds/vector.c", "81",
         "Stack, singly linked list, dynamic array"],
        ["ds/queue.c, ds/dsu.c, ds/bst.c", "145",
         "Circular queue, union-find, binary search tree"],
        ["ds/heap.c, ds/trie.c, ds/hashmap.c", "207",
         "Binary min-heap, prefix tree, chained hash map"],
        ["graph.c", "178", "The hypergraph, BFS reachability, family counting"],
        ["loader.c", "151", "CSV reader for the curated dataset"],
        ["rxntext.c", "321", "Free-text reaction parser and writer"],
        ["smiles.c", "129", "SMILES bracket and ring-closure checking"],
        ["plan.c", "133", "Post-order plan construction, Graphviz export"],
        ["dijkstra.c", "150", "Baseline solver and route verdict"],
        ["bpath.c", "85", "The correct shortest-hyperpath solver"],
        ["pareto.c", "223", "Two-objective solver"],
        ["scenarios.c, benchmark.c", "263", "Boundary cases T1-T5; scaling measurements"],
        ["ui.c, main.c, util.c, strbuf.c", "816",
         "Terminal presentation, menu, portability helpers"],
        ["tests/test_main.c", "392", "84 automated checks"],
    ], [3100, 900, 4900],
        "Table 3.1  Module breakdown. The algorithm the entire project "
        "argues for, bpath.c, is 85 lines.")

    x += h2("3.2  Coding practices")
    x += h3("Modularity")
    x += p("Each data structure occupies its own header and source pair of "
           "between 21 and 83 lines and performs exactly one job. None of "
           "them refers to chemistry; ds/heap.c stores a (double, int) pair "
           "and has no knowledge of molecules. All three solvers are built "
           "on the same public surface offered by graph.c, which is what "
           "makes the comparison between them fair: they differ in "
           "algorithm, not in the information available to them.")
    x += h3("Readability")
    x += p("Comments explain why rather than what. The doubling strategy in "
           "the dynamic array is commented because the reason is not visible "
           "in the code; the push operation itself is not. Technique names "
           "are used explicitly so that a reader can look them up: cycle "
           "guard, AND rule, path compression, lazy deletion, post-order "
           "traversal.")
    x += h3("Maintainability and memory ownership")
    x += p("A single ownership rule applies throughout: whoever creates a "
           "structure frees it. Every structure exposes a matching pair of "
           "initialise and free functions. Allocation is routed through "
           "xmalloc, xcalloc and xrealloc in util.c, which report and exit "
           "on exhaustion. This is a deliberate simplification: in a program "
           "of this size there is no useful recovery from an allocation "
           "failure, and making allocation infallible removes a conditional "
           "from every call site across the codebase. There are no global "
           "variables other than the benchmark's random seed.")

    x += h2("3.3  Notable implementation decisions")
    x += h3("Post-order plan construction from a single stack")
    x += p("Building a plan requires each molecule to be counted once "
           "however many branches need it, and requires reactions to appear "
           "only after the reactions that produce their reactants. "
           "Recursion would give the ordering naturally but risks "
           "overflowing the call stack. An explicit stack is used instead, "
           "with a sign trick encoding the two phases of a visit: a "
           "non-negative value m means expand m, and the value -(m+1) means "
           "that m's reactants are complete and m should now be emitted.")
    x += code("""stack_push(&st, target);
while (!stack_empty(&st)) {
    int x = stack_pop(&st);
    if (x < 0) {                    /* phase 2: emit */
        int m = -x - 1;
        ... add the reaction, or pay for the purchase ...
        continue;
    }
    if (seen[x]) continue;          /* shared intermediate: only once */
    seen[x] = 1;
    stack_push(&st, -(x + 1));      /* emit after the reactants */
    for (each reactant of made_by[x])
        if (!seen[reactant]) stack_push(&st, reactant);
}""")
    x += p("The seen[] array performs two duties simultaneously: it prevents "
           "non-termination on cycles, and it is precisely the mechanism by "
           "which a shared intermediate contributes to the cost exactly "
           "once. The encoding is sound because molecule identifiers are "
           "non-negative, so the sign is a free additional bit.")

    x += h3("Parsing input that shares its punctuation with SMILES")
    x += p("Users may type reactions directly. The difficulty is that the "
           "characters the syntax needs as separators are also meaningful "
           "inside SMILES strings: '+' separates reactants but also denotes "
           "a charge as in [NH4+]; '@' introduces the cost figures but also "
           "denotes chirality as in [C@H]; '-' forms the arrow but is also a "
           "single bond. The rule adopted is depth-zero scanning: a "
           "separator counts only when it lies outside every parenthesis and "
           "bracket.")
    x += code("""static char *find_outside_brackets(char *s, char c) {
    int depth = 0;
    for (; *s; s++) {
        if (*s == '(' || *s == '[') depth++;
        else if (*s == ')' || *s == ']') depth -= (depth > 0);
        else if (*s == c && depth == 0) return s;
    }
    return NULL;
}""")
    x += p("Consequently the line [NH4+] + C[C@H](N)C -> Product @ 1.0 1.0 "
           "parses as two reactants with a cost of 1.0 and a hazard of 1.0, "
           "leaving the SMILES intact. A dedicated unit test covers exactly "
           "this case, since it is the most likely place for the parser to "
           "break.")

    x += h3("Distinguishing a SMILES string from a chemical name")
    x += p("Before warning that a string is malformed SMILES, the program "
           "must establish that it is SMILES at all. This is harder than it "
           "appears, because chemical names employ the same punctuation: "
           "1-(4-Isobutylphenyl)ethanol contains parentheses and hyphens, as "
           "does a SMILES string. Two tests must both succeed. The first is "
           "structural: the text must contain a bracket, an equals sign or a "
           "hash, or a run of lowercase letters. The second requires every "
           "letter outside square brackets to spell an atom of the organic "
           "subset B, C, N, O, P, S, F, Cl, Br, I or their lowercase "
           "aromatic forms. The second test performs the real work: the "
           "letter 'u' in Isobutyl and the 'y' in Hydroxy are not elements. "
           "Without it the program incorrectly flagged half of the dataset's "
           "chemical names as malformed SMILES, a defect that was found by "
           "inspecting the output and is now covered by tests.")

    x += h2("3.4  Cross-platform portability")
    x += p("The program compiles and runs identically on Linux, Windows and "
           "macOS. Every point at which operating systems differ is wrapped "
           "exactly once, and only two source files contain a conditional "
           "compilation directive.")
    x += table([
        ["Difference between platforms", "Where it is handled"],
        ["mkdir against _mkdir", "util.c, make_dir"],
        ["strcasecmp is not standard C", "util.c, compare_ignore_case"],
        ["isatty, console colour mode, Sleep against nanosleep", "ui.c"],
        ["rand() differs between platforms", "benchmark.c, own xorshift32 generator"],
        [".exe suffix, del against rm", "Makefile, OS check"],
        ["MSVC warning configuration", "CMakeLists.txt"],
    ], [5200, 3700],
        "Table 3.2  Platform differences and the single place each is "
        "resolved.")
    x += p("The benchmark cannot use the standard rand(), because the same "
           "seed produces different sequences on different platforms and C "
           "libraries, which would make the measured figures "
           "incomparable between machines. An eight-line xorshift32 "
           "generator is used instead, so the numbers reported in Chapter 4 "
           "are reproducible on any system.")

    x += h2("3.5  The terminal interface")
    x += p("The program presents an interactive menu in which every entry "
           "names the data structure that implements it, so the interface "
           "doubles as a tour of the project.")
    x += image(S("menu.png"), 4.7,
               "Figure 3.1  The main menu, showing the network summary "
               "produced by breadth-first search, union-find and the hash map.")
    x += p("Colour and animation are used to convey information rather than "
           "for decoration: green indicates an executable plan, amber an "
           "incomplete one, red an impossible one. The whole presentation "
           "layer obeys one rule, implemented in ui.c, which makes it safe "
           "in a program that is also piped, tested and redirected:")
    x += code("fancy = is_terminal() && getenv(\"NO_COLOR\") == NULL;")
    x += p("When that condition is false, every colour constant becomes an "
           "empty string, box-drawing characters fall back to ASCII, "
           "spinners and progress bars print nothing at all, animation "
           "delays are skipped, and the pause prompt does not wait. "
           "Redirecting the demonstration into a file therefore produces "
           "clean plain text containing no escape sequences, and the "
           "automated test suite is entirely unaffected.")
    x += p("Menu option 4 allows a user to enter a reaction network directly, "
           "using chemical names or SMILES strings, and solve it immediately. "
           "Molecules that the parser has not previously encountered are "
           "created automatically as non-purchasable intermediates, so a "
           "completely new network can be typed without any declarations "
           "beyond stating what can be bought.")
    x += image(S("editor_crop.png"), 4.6,
               "Figure 3.2  Menu option 4. A network typed by hand in SMILES, "
               "with a deliberately malformed line reported by number and "
               "the remaining reactions still loaded and solved.")
    return x


def chapter4():
    x = h1("Results and Discussion", 4)

    x += h2("4.1  Execution outcome on the curated dataset")
    x += p("The supplied dataset contains 49 molecules, of which 25 are "
           "purchasable, and 34 reactions covering the synthesis of aspirin, "
           "paracetamol, ibuprofen, lidocaine and a convergent heterocyclic "
           "target. Breadth-first search establishes that 45 of the 49 "
           "molecules are genuinely obtainable, and union-find identifies 6 "
           "independent reaction families. The hash map holds 98 keys, two "
           "per molecule, because each is registered under both its chemical "
           "name and its SMILES string.")
    x += image(S("query.png"), 4.85,
               "Figure 4.1  Planning aspirin. The baseline is trapped by "
               "reaction R07, which requires an unobtainable catalyst; "
               "B-Path returns a valid two-step plan; the Pareto search "
               "returns six distinct trade-offs.")
    x += p("The result demonstrates the central claim directly. Flattened "
           "Dijkstra reports a cost of 2.60 and selects reaction R07, which "
           "requires Restricted_SuperCat_X, a catalyst that can neither be "
           "purchased nor synthesised. The route is therefore chemically "
           "impossible, and the program labels it as such, identifying the "
           "offending reactant on the step where it occurs. B-Path blocks "
           "R07, because its reactant counter never reaches zero, and "
           "returns a valid two-step plan at a cost of 6.60. The Pareto "
           "search returns six routes spanning the full trade-off between "
           "cost and hazard.")

    x += h2("4.2  Handling of special and edge cases")
    x += p("Five miniature networks were constructed by hand, each small "
           "enough to verify by inspection, and each isolating exactly one "
           "way in which flattening fails. They run as assertions within the "
           "test suite and can also be executed with full output.")
    x += table([
        ["ID", "Scenario", "Flattened Dijkstra", "B-Path"],
        ["T1", "Cheap reaction requires an unavailable co-reactant",
         "IMPOSSIBLE — selects it anyway, claiming 3.00",
         "Rejects it; returns the valid route at 12.50"],
        ["T2", "Reversible reaction A ↔ B (a cycle)",
         "EXECUTABLE — terminates at 8.00",
         "Terminates at 8.00 via the cycle guard"],
        ["T3", "Target produced by no reaction",
         "Correctly reports unreachable", "Correctly reports unreachable"],
        ["T4", "Sole route needs a reactant that cannot be made",
         "IMPOSSIBLE — still returns a route",
         "Correctly reports that no plan exists"],
        ["T5", "Two branches sharing one intermediate",
         "INCOMPLETE — claims 8.00, omits a step",
         "Tree cost 14.00, true plan cost 9.00"],
    ], [500, 2600, 2900, 2900],
        "Table 4.1  The five boundary scenarios. All five pass.")
    x += p("T2 is the control case and is as important as the failures: it "
           "is the single situation in which flattening is harmless, because "
           "the route is a straight chain with one reactant per step and "
           "nothing to converge. Its presence demonstrates that the other "
           "failures arise specifically from the AND constraint rather than "
           "from any general defect in Dijkstra's algorithm.")
    x += p("T5 deserves particular attention because it exposes the second, "
           "subtler failure mode. Every reactant in T5 is obtainable and "
           "nothing is impossible, yet the baseline's answer remains "
           "unusable: a path cannot describe two branches joining, so the "
           "returned route omits the step that produces P1 and its quoted "
           "cost of 8.00 understates the true cost of 9.00.")
    x += image(S("scen_t1.png"), 5.0,
               "Figure 4.2  Scenario T1 executing. The baseline selects the "
               "cheap reaction and is graded impossible, with the offending "
               "reactant named on the step where it occurs; B-Path rejects "
               "it and returns the valid route.")

    x += h2("4.3  Comparative assessment at scale")
    x += p("Randomly generated networks were produced at four sizes, with 30 "
           "target queries at each size. Molecules are numbered so that "
           "reactions always run from lower to higher identifiers, "
           "guaranteeing an acyclic network; one fiftieth of the molecules "
           "are dead ends that no reaction produces, and reactions involving "
           "a dead end are deliberately given a low cost in order to tempt "
           "the baseline into selecting them. The trap rate is therefore "
           "generated by the experiment rather than assumed.")
    x += image(S("bench.png"), 6.3,
               "Figure 4.3  Benchmark output. Both Dijkstra columns report "
               "percentages of the routes it returned, and both represent "
               "defective answers.")
    x += table([
        ["Molecules", "Reactions", "Dijkstra (ms)", "B-Path (ms)",
         "Impossible", "Incomplete", "Adj. lists", "Matrix"],
        ["1,000", "1,569", "0.19", "0.12", "40.0%", "50.0%", "117 KB", "1.5 MB"],
        ["5,000", "7,769", "0.82", "0.52", "40.0%", "53.3%", "582 KB", "37 MB"],
        ["20,000", "31,117", "5.76", "3.33", "43.3%", "50.0%", "2.3 MB", "594 MB"],
        ["50,000", "77,899", "28.11", "19.58", "43.3%", "56.7%", "5.7 MB", "3.6 GB"],
    ], [1150, 1150, 1250, 1150, 1150, 1150, 1000, 900],
        "Table 4.2  Runtime, defect rate and memory across four network sizes.")

    x += h3("Correctness")
    x += p("The two defective verdicts together account for 90% to 100% of "
           "everything the baseline returns. At 50,000 molecules the split "
           "is 43.3% impossible and 56.7% incomplete, totalling exactly "
           "100%: not one usable route. B-Path produced no defective answer "
           "at any size.")
    x += image(S("fig_correctness.png"), 5.6,
               "Figure 4.4  The proportion of flattened-Dijkstra answers "
               "that cannot be used, decomposed into the two failure modes.")
    x += p("The decomposition is itself a result. An earlier version of this "
           "work reported a single boolean validity flag, which measured "
           "only the impossible category and placed the figure at "
           "approximately 40%. Separating the two modes revealed that "
           "incomplete routes are both more common, at 50% to 57%, and more "
           "fundamental: a path cannot express convergence, so any "
           "convergent target defeats flattening even when every chemical "
           "involved is perfectly obtainable.")

    x += h3("Runtime and memory")
    x += p("B-Path is not merely correct but faster, by approximately 30% in "
           "wall-clock terms, because its AND-gate rejects reactions before "
           "they are relaxed and therefore performs strictly less work. Both "
           "algorithms are O((V + R) log V). The Dijkstra timing includes "
           "the cost of validating its own route, which is a fair "
           "comparison, since without that validation its answer cannot be "
           "trusted at all. The headline conclusion is that correctness here "
           "costs nothing.")
    x += image(S("fig_scaling.png"), 6.3,
               "Figure 4.5  Runtime per query and memory required to store "
               "the network. The incidence-matrix representation reaches "
               "3.6 GB while the adjacency lists remain below 6 MB.")
    x += p("From 1,000 to 50,000 molecules, a factor of 50, B-Path's time "
           "rises from 0.12 ms to 19.58 ms, a factor of approximately 163. "
           "This is somewhat worse than the factor of about 78 implied by "
           "the complexity bound, which is expected: cache behaviour "
           "degrades as the working arrays exceed the processor caches, and "
           "the mean number of reactions per molecule rises slightly with "
           "network size.")

    x += h2("4.4  Convergent routes and the cost of double counting")
    x += p("The search computes the cost of a product as the reaction cost "
           "plus the sum of its reactant costs. That recursion describes a "
           "tree, in which each reactant contributes its entire sub-cost. A "
           "real synthesis is a directed acyclic graph: if two branches "
           "require the same intermediate, one batch is prepared and divided "
           "between them, and it is paid for once. The program therefore "
           "reports two figures.")
    x += image(S("fig_convergent.png"), 4.7,
               "Figure 4.6  Tree cost against true plan cost for the two "
               "convergent cases in the project.")
    x += p("For the convergent heterocyclic target in the dataset, which "
           "shares an acetylacetone intermediate between two branches, the "
           "tree cost is 36.20 and the true plan cost is 24.30: a third of "
           "the apparent price is double counting. Computing true DAG costs "
           "during the search would require tracking, for every partial "
           "solution, the set of intermediates already paid for, which turns "
           "a shortest-path problem into a set-cover-like problem and is "
           "NP-hard. The design adopted is therefore to search on tree cost "
           "and report plan cost, printing both so that the discrepancy is "
           "visible rather than concealed. Because the plan cost of a "
           "convergent synthesis is always less than or equal to its tree "
           "cost, the reported figure is never an overstatement. This is a "
           "genuine approximation and is identified as such.")

    x += h2("4.5  The cost against hazard trade-off")
    x += p("For aspirin the Pareto search returns six routes in which no "
           "route is beaten by another in both objectives simultaneously.")
    x += image(S("fig_pareto.png"), 5.6,
               "Figure 4.7  The Pareto front for aspirin. The cheapest route "
               "is seven times more hazardous than the greenest; the "
               "greenest is three times more expensive than the cheapest.")
    x += p("The practical value of the front is that it presents the "
           "decision rather than making it. Classical acetylation with "
           "acetic anhydride costs 6.60 at a hazard of 17.70; biocatalytic "
           "acetylation using a lipase costs 19.80 at a hazard of 2.40. A "
           "single weighted score would have selected one of these and "
           "hidden the other. The correctness of the front was verified "
           "rather than assumed: rebuilding with the per-molecule front "
           "limit raised from 16 to 64 produces identical output for every "
           "target in the dataset, confirming that the bound does not bind.")

    x += h2("4.6  Validation and verification")
    x += p("The test suite comprises 84 automated checks covering every data "
           "structure, the graph model, both input readers, all three "
           "solvers and the five scenarios. It does not halt at the first "
           "failure, so one defect cannot conceal the state of everything "
           "else.")
    x += p("Several of the tests exist because they caught real defects "
           "during development. A round-trip test writes the dataset out as "
           "text, reads it back and asserts that molecule count, reaction "
           "count, hash-map key count and the computed cost of aspirin are "
           "all preserved; the key count is the sharp assertion, because it "
           "fails if SMILES strings are lost. That test was added after the "
           "network summary was observed to report 48 molecules and 48 keys "
           "instead of 49 and 98. A second test verifies that "
           "[NH4+] + C[C@H](N)C -> Product parses as two reactants, "
           "protecting the depth-zero scanning rule described in "
           "Section 3.3.")
    x += p("Memory correctness was established using undefined-behaviour "
           "sanitizers in trapping mode, together with glibc heap checking "
           "through MALLOC_CHECK_ and MALLOC_PERTURB_, and static analysis "
           "with gcc -fanalyzer. The complete demonstration runs clean under "
           "all three. The project was additionally cross-compiled for "
           "Windows with MinGW-w64 and built through CMake with ctest.")
    x += image(S("trie_crop.png"), 5.4,
               "Figure 4.8  Prefix search. The trie locates matches in time "
               "proportional to the length of the typed prefix, "
               "independently of how many molecules exist.")

    x += h2("4.7  Limitations and potential refinements")
    x += p("The limitations below are stated explicitly rather than "
           "discovered later. None affects correctness on the dataset "
           "studied; each would become significant at a larger scale.")
    x += bullets([
        "**Search bias from tree cost.  **Because the search compares tree "
        "costs, it could in principle prefer a route whose tree cost is "
        "lower but whose true plan cost is higher than an alternative that "
        "shares more intermediates.",
        "**Trie memory.  **Each trie node holds 95 child pointers, almost "
        "all null. A child map or ternary search tree would be far more "
        "compact on a large chemical database.",
        "**Tree balance.  **The binary search tree does not self-balance. "
        "On the 49-molecule dataset its height is 12 against a best case "
        "of 6, and the program prints this figure so the cost is visible.",
        "**Pareto bound.  **The per-molecule front is capped at 16 labels. "
        "The cap does not bind on this dataset, but a richer network could "
        "lose genuine options.",
        "**Single product per reaction.  **By-products are not modelled; a "
        "reaction with two useful products must be written as two reactions.",
        "**Chemical validity.  **The SMILES checker verifies brackets and "
        "ring closures but not valence, so a chemically meaningless but "
        "structurally well-formed string is accepted.",
    ])
    return x


def chapter5():
    x = h1("Conclusion and Future Scope", 5)

    x += h2("5.1  Summary of key findings")
    x += p("This project set out to determine whether the natural way of "
           "applying shortest-path search to chemical reaction networks is "
           "sound, and found that it is not. Representing a multi-reactant "
           "reaction as a set of independent edges discards the requirement "
           "that all reactants be present simultaneously, and the "
           "consequence is not marginal: between 90% and 100% of the routes "
           "the flattened baseline returns cannot be used, and at the "
           "largest network tested none of them could.")
    x += p("The decomposition of that failure into two distinct modes is the "
           "most useful result of the work. Impossible routes, which invoke "
           "an unobtainable reactant, are the failure usually cited in the "
           "literature and account for 40% to 43% of answers. Incomplete "
           "routes, which omit the steps producing their own reactants and "
           "therefore understate cost, are more common at 50% to 57% and are "
           "the more fundamental objection, because they arise from the "
           "structure of a path itself rather than from any property of the "
           "dataset. A path cannot express two branches joining, so any "
           "convergent synthesis defeats flattening even when every chemical "
           "involved is perfectly obtainable.")
    x += p("The corresponding positive result is that correctness is "
           "available at no asymptotic cost. B-Path enforces the AND "
           "constraint with a per-reaction counter decremented once per "
           "reactant across the entire run, leaving the bound at "
           "O((V + R) log V), identical to the baseline. In practice it ran "
           "approximately 30% faster, because the gate rejects reactions "
           "before they are relaxed. The correct algorithm is also the "
           "smaller one, at 85 lines.")
    x += p("Selecting structures to match the shape of the data produced the "
           "largest single saving in the project. Reaction networks are "
           "sparse, because a molecule participates in a handful of "
           "reactions rather than thousands; adjacency lists therefore "
           "required 5.7 MB where an incidence matrix would have required "
           "3.6 GB at 50,000 molecules, a difference not of efficiency but "
           "of feasibility.")

    x += h2("5.2  Real-world applicability")
    x += p("The AND constraint that motivates this work is not peculiar to "
           "chemistry. The same structure appears wherever an item requires "
           "several inputs simultaneously: assembling a product from a bill "
           "of materials, building software from packages whose "
           "dependencies must all be satisfied, scheduling tasks whose "
           "prerequisites must all complete, and planning in artificial "
           "intelligence where an action has several preconditions. In each "
           "case flattening the requirement into independent edges "
           "introduces exactly the two failure modes quantified here, and "
           "the counter-based hyperpath search transfers unchanged.")
    x += p("Within computational chemistry specifically, the two-objective "
           "extension addresses a live industrial concern. Green chemistry "
           "metrics are increasingly used alongside cost in process "
           "selection, and presenting a manufacturer with the complete "
           "Pareto front rather than a single weighted winner leaves the "
           "trade-off where it belongs, with the chemist.")

    x += h2("5.3  Additional innovation")
    x += bullets([
        "**Two-objective hyperpath search.  **The Pareto extension maintains "
        "a non-dominated front at every molecule rather than a single best "
        "cost, and reconstructs each route from an immutable label pool so "
        "that displaced labels remain valid for reconstruction.",
        "**A three-state verdict.  **Rather than reporting validity as a "
        "boolean, each baseline route is graded executable, incomplete or "
        "impossible. This distinction revealed that the more common failure "
        "mode had previously been invisible to the measurement.",
        "**Separation of tree cost from plan cost.  **Both figures are "
        "computed and both are reported, making the cost of double counting "
        "explicit: 36.20 against 24.30 on the convergent target.",
        "**A user-writable reaction format.  **Networks may be typed "
        "directly using chemical names or SMILES, with depth-zero scanning "
        "so that SMILES punctuation is never mistaken for syntax.",
    ])

    x += h2("5.4  Future scope")
    x += bullets([
        "**Yield as a third objective.  **The dataset already records a "
        "yield percentage per reaction. Extending the Pareto front to three "
        "dimensions would let overall yield be traded against cost and "
        "hazard.",
        "**Exact convergent costing.  **Replacing the tree-cost "
        "approximation with a search over sets of shared intermediates, "
        "most plausibly through a bounded heuristic given the NP-hardness "
        "of the exact problem.",
        "**Self-balancing search tree.  **Replacing the binary search tree "
        "with an AVL or red-black tree to guarantee logarithmic height.",
        "**Scalable trie representation.  **Replacing fixed 95-pointer "
        "nodes with a child map or ternary search tree for chemical "
        "databases of realistic size.",
        "**K-shortest hyperpaths.  **Returning the best k plans rather than "
        "a single plan per Pareto point, giving a chemist alternatives when "
        "the optimal route proves impractical in the laboratory.",
        "**Integration with a real chemistry toolkit.  **Delegating SMILES "
        "interpretation to an established library would permit genuine "
        "valence checking and reaction templates in place of the structural "
        "checks implemented here.",
    ])
    return x


def references():
    refs = [
        "E. J. Corey and W. T. Wipke, “Computer-assisted design of "
        "complex organic syntheses,” Science, vol. 166, no. 3902, "
        "pp. 178–192, 1969.",
        "G. Gallo, G. Longo, S. Pallottino, and S. Nguyen, “Directed "
        "hypergraphs and applications,” Discrete Applied Mathematics, "
        "vol. 42, no. 2–3, pp. 177–201, 1993.",
        "E. W. Dijkstra, “A note on two problems in connexion with "
        "graphs,” Numerische Mathematik, vol. 1, no. 1, pp. 269–271, "
        "1959.",
        "S. Nguyen and S. Pallottino, “Hyperpaths and shortest "
        "hyperpaths,” in Combinatorial Optimization, Lecture Notes in "
        "Mathematics, vol. 1403, Berlin: Springer, 1989, pp. 258–271.",
        "S. Krieger and J. Kececioglu, “Fast approximate shortest "
        "hyperpaths for inferring pathways in cell signaling "
        "hypergraphs,” Algorithms for Molecular Biology, vol. 18, "
        "art. 5, 2023.",
        "M. H. S. Segler, M. Preuss, and M. P. Waller, “Planning "
        "chemical syntheses with deep neural networks and symbolic AI,” "
        "Nature, vol. 555, no. 7698, pp. 604–610, 2018.",
        "B. Chen, C. Li, H. Dai, and L. Song, “Retro*: Learning "
        "retrosynthetic planning with neural guided A* search,” in "
        "Proc. 37th Int. Conf. Machine Learning (ICML), 2020, "
        "pp. 1608–1616.",
        "D. Weininger, “SMILES, a chemical language and information "
        "system. 1. Introduction to methodology and encoding rules,” "
        "Journal of Chemical Information and Computer Sciences, vol. 28, "
        "no. 1, pp. 31–36, 1988.",
        "P. T. Anastas and J. C. Warner, Green Chemistry: Theory and "
        "Practice. Oxford, U.K.: Oxford University Press, 1998.",
        "T. H. Cormen, C. E. Leiserson, R. L. Rivest, and C. Stein, "
        "Introduction to Algorithms, 4th ed. Cambridge, MA, USA: MIT Press, "
        "2022.",
        "R. E. Tarjan, “Efficiency of a good but not linear set union "
        "algorithm,” Journal of the ACM, vol. 22, no. 2, "
        "pp. 215–225, 1975.",
        "M. Ehrgott, Multicriteria Optimization, 2nd ed. Berlin, Germany: "
        "Springer, 2005.",
    ]
    x = h1("References")
    for i, r in enumerate(refs, 1):
        runs = run(f"[{i}]\t") + run(r)
        x += para(runs, align="both", after=120, ind=480)
    return x


def toc_entries():
    """(indent level, text, the heading it should point at)"""
    return [
        (0, "Abstract", "Abstract"),
        (0, "Chapter 1: Introduction", "Chapter 1: Introduction"),
        (1, "1.1  The problem", None),
        (1, "1.2  Why this is a data structures problem", None),
        (1, "1.3  The central difficulty", None),
        (1, "1.4  The two ways flattening fails", None),
        (1, "1.5  Objectives", None),
        (0, "Chapter 2: Solution Design", "Chapter 2: Solution Design"),
        (1, "2.1  System architecture", None),
        (1, "2.2  The hypergraph model", None),
        (1, "2.3  Data structures: selection and justification", None),
        (1, "2.4  Algorithms", None),
        (1, "2.5  Flow chart and its description", None),
        (0, "Chapter 3: Implementation Details", "Chapter 3: Implementation Details"),
        (1, "3.1  Implementation approach", None),
        (1, "3.2  Coding practices", None),
        (1, "3.3  Notable implementation decisions", None),
        (1, "3.4  Cross-platform portability", None),
        (1, "3.5  The terminal interface", None),
        (0, "Chapter 4: Results and Discussion", "Chapter 4: Results and Discussion"),
        (1, "4.1  Execution outcome on the curated dataset", None),
        (1, "4.2  Handling of special and edge cases", None),
        (1, "4.3  Comparative assessment at scale", None),
        (1, "4.4  Convergent routes and the cost of double counting", None),
        (1, "4.5  The cost against hazard trade-off", None),
        (1, "4.6  Validation and verification", None),
        (1, "4.7  Limitations and potential refinements", None),
        (0, "Chapter 5: Conclusion and Future Scope", "Chapter 5: Conclusion and Future Scope"),
        (1, "5.1  Summary of key findings", None),
        (1, "5.2  Real-world applicability", None),
        (1, "5.3  Additional innovation", None),
        (1, "5.4  Future scope", None),
        (0, "References", "References"),
    ]


def body():
    return chapter1() + chapter2() + chapter3() + chapter4() + chapter5() + references()
