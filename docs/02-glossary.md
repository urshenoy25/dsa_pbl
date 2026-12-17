# 2. Glossary

Every term used in the code, the output or the documentation. Chemistry
terms are explained for a programmer; computing terms are explained for
someone who has not met them yet.

## Chemistry

**Molecule** — a chemical substance. In this project a molecule is a vertex,
and all the program knows about it is a name, a SMILES string, whether it
can be bought, and what buying it costs.

**Reaction** — a recipe turning a set of molecules into one new molecule.
In this project a reaction is a hyperedge. Written `A + B -> C`.

**Reactant** — a molecule consumed by a reaction. The left side of the
arrow. All of them are needed.

**Product** — the molecule a reaction produces. The right side. Every
reaction here has exactly one.

**Co-reactant** — the *other* reactants of a reaction, from the point of
view of one of them. The thing flattened Dijkstra forgets about.

**Purchasable / starting material** — a molecule you can simply buy, so no
reaction is needed to obtain it. These are where every search starts.
Written `buy X cost hazard` in the text format, `purchasable=1` in the CSV.

**Intermediate** — a molecule that is neither purchasable nor the final
target: something you make on the way to the target.

**Target** — the molecule you are trying to make.

**Retrosynthesis** — planning a synthesis by working backwards from the
target towards purchasable materials. (Our search actually runs *forwards*
from the purchasable set; see [Algorithms](06-algorithms.md) for why.)

**Convergent synthesis** — a synthesis where two or more branches are made
separately and then joined. The opposite of a *linear* synthesis, which is
one long chain. Convergent routes are the ones a path cannot describe.

**Shared intermediate** — a molecule used by more than one branch of a
convergent synthesis. You make a batch once and split it, so you pay for it
once; this is why plan cost differs from tree cost.

**Hazard / green score** — a single number standing in for how
environmentally bad a reaction or reagent is: solvent toxicity, waste
produced, energy. Low is good. Real green chemistry uses several measures;
one number is enough to demonstrate the trade-off.

**SMILES** — *Simplified Molecular Input Line Entry System*, the standard
way to write a molecule as a line of text. `CCO` is ethanol, `c1ccccc1` is
benzene, `CC(=O)Oc1ccccc1C(=O)O` is aspirin. Lowercase letters mean aromatic
atoms; digits mark where a ring closes; brackets hold unusual atoms such as
`[NH4+]`. See [File formats](08-formats.md).

**Aromatic** — a ring of atoms sharing electrons, such as benzene. Written
in lowercase in SMILES. The program only cares that lowercase letters are
legal characters.

## Graph theory

**Graph** — a set of vertices joined by edges.

**Vertex (node)** — one item in a graph. Here, a molecule.

**Edge** — a connection between two vertices. **Directed** means it has a
direction: `A -> B` is not `B -> A`.

**Hypergraph** — a graph where one connection may join *many* vertices
instead of exactly two.

**Hyperedge** — that connection. Here it is a **B-arc**: a set of tail
vertices (the reactants) pointing at one head vertex (the product). "B" is
for *backward*, the standard name in the literature for this shape.

**B-hyperpath** — the hypergraph version of a path: not a line of vertices,
but the whole set of hyperedges you must fire, starting from a known set of
vertices, to reach a target. A synthesis plan is a B-hyperpath.

**AND-node / AND condition** — a vertex that becomes available only when
*all* of its inputs are available, rather than any one of them. Every
reaction is an AND condition over its reactants. This single property is why
ordinary shortest path does not work.

**Flattening** — replacing a hyperedge `{A,B} -> C` with ordinary edges
`A -> C` and `B -> C`. Makes the problem look solvable by Dijkstra, at the
price of being wrong.

**DAG (directed acyclic graph)** — a directed graph with no cycles. A
correct synthesis plan is a DAG: you never need a molecule in order to make
itself. Note it is a DAG and not a *tree*, because a shared intermediate
has two parents — exactly the case that makes tree cost wrong.

**Cycle** — a path that returns to where it started. Reaction networks
contain them, because many reactions are reversible (`A -> B` and
`B -> A`). A search that does not guard against cycles can loop forever.

**Reachability** — whether you can get to a vertex at all. Here: whether a
molecule can be made from the purchasable set, ignoring cost.

**Adjacency list** — storing, for each vertex, a list of its connections.
Memory is proportional to the number of connections.

**Incidence matrix** — storing a full molecules × reactions grid instead.
Simple but enormous: see the benchmark, where it reaches 3.7 GB against
6 MB for the lists.

**Forward star / backward star** — the two adjacency lists a hypergraph
needs: for each molecule, the reactions that *consume* it (`uses`) and the
reactions that *produce* it (`makes`).

**Connected component** — a group of vertices reachable from one another,
ignoring direction. The program counts these with Union-Find and calls them
*reaction families*: independent islands of chemistry in the dataset.

## Algorithms

**Dijkstra's algorithm** — the standard cheapest-path algorithm. Repeatedly
take the nearest unfinished vertex, mark it finished, and relax its
neighbours. Correct on ordinary graphs with non-negative weights; wrong
here, for the reasons in [Overview](01-overview.md).

**Relax** — the step "if going through `u` makes `v` cheaper, record that".

**Finalise / settle** — mark a vertex as done, meaning its cheapest cost is
now known and will not change. The `done[]` array.

**B-Path** — this project's name for the shortest B-hyperpath search. Like
Dijkstra, except a reaction may only fire once *every* reactant is
finalised. Implemented in `src/bpath.c`.

**Counter method** — how the AND condition is enforced: give each reaction a
counter set to its number of reactants, decrement it whenever one of them is
finalised, and fire the reaction when it hits zero. The `need[]` array.

**Label-correcting search** — a search that keeps revisiting vertices
whenever new information arrives, driven by a worklist queue, instead of
finalising each vertex once. The Pareto solver works this way, because a
vertex can gain a better option long after it was first reached.

**Lazy deletion** — instead of updating an item's priority inside the heap,
push a second copy with the new priority and ignore the stale one when it
comes out. Used so the heap can stay simple. See
[Design decisions](12-design-decisions.md).

**Decrease-key** — the heap operation lazy deletion avoids: lowering the
priority of an item already in the heap, which needs the heap to track where
every item lives.

**Pareto front / non-dominated set** — given two objectives, the set of
options where no other option beats an option on both at once. The routes
worth showing a chemist.

**Dominates** — option A dominates B when A is at least as good on both cost
and hazard. Dominated options are discarded.

**Post-order traversal** — visiting a node only after all of its children.
Gives the steps of a plan in runnable order: make the ingredients, then use
them.

**Amortised O(1)** — the average cost per operation over many operations,
even though one occasional operation is expensive. Pushing to a dynamic
array is amortised O(1): usually instant, occasionally a full copy.

**Inverse Ackermann** — the growth rate of Union-Find's cost per operation.
It is below 5 for any input that fits in the universe, so it counts as
constant in practice.

## This project's own terms

**Tree cost** — the cost the search computes by adding up reactant costs.
A shared intermediate is counted once per use, so this can overstate.

**Plan cost** — the true cost of the finished plan, where every reaction and
every purchase is paid for exactly once. Always what the program reports as
the answer. See [Plans and costs](07-plans-and-costs.md).

**Verdict** — the program's judgement on a route Dijkstra returned, one of:
  - **executable** — a complete plan, every step present;
  - **incomplete** — every reactant is obtainable, but steps that make them
    are missing, so the quoted cost is too low;
  - **impossible** — a reactant can never be bought or made.

**Makeable** — a molecule that can really be produced from the purchasable
set, respecting the AND condition. Computed by breadth-first search in
`graph_makeable`.

**Reaction family** — a connected component of the network; independent
islands of chemistry. Counted with Union-Find.

**Scenario (T1–T5)** — the five hand-built miniature networks that each
isolate one failure mode. See [Testing](10-testing.md).

**Note (parse note)** — a message from the reaction-text parser: an
**error** means the line was rejected, a **warning** means the line was
accepted but something looked odd.

---

Next: [Architecture](03-architecture.md) — how the files fit together.
