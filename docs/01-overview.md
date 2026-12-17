# 1. Overview

## The real-world problem

A pharmaceutical chemist is asked to make a molecule — say aspirin. Aspirin
is not something you can order in bulk; you have to build it from simpler
chemicals that *are* for sale. Working backwards from the target to
purchasable starting materials is called **retrosynthesis**, and planning it
is one of the standard hard problems in computational chemistry.

There is rarely one answer. Aspirin can be made at least six different ways
in our small dataset. They differ in two things a company cares about:

- **cost** — the price of the reagents and of running the reaction;
- **hazard** — how toxic the solvents are and how much waste is produced.

These two usually pull in opposite directions. The cheapest route to aspirin
uses acetic anhydride, which is cheap and nasty. The cleanest route uses an
enzyme, which is gentle and expensive. A planner that only reports "the
cheapest route" hides that choice from the chemist.

So the program answers three questions:

1. Can this molecule be made at all from what we can buy?
2. If so, what is the cheapest way, and what does it actually cost?
3. What are the other sensible trade-offs between cost and hazard?

## Why this is a data structures project

Translate the chemistry into computing terms:

- each **molecule** is a vertex;
- each **reaction** is a connection from a set of molecules to one molecule;
- "can I make X?" is a **reachability** question;
- "what is the cheapest way?" is a **shortest path** question.

So it looks like a graph problem, and the standard tool for cheapest-path
problems is Dijkstra's algorithm. That is exactly the trap.

## The central idea

In an ordinary graph an edge joins **one** vertex to **one** vertex. To get
to a vertex you need to arrive from a single predecessor.

A chemical reaction is not like that:

```
Salicylic acid  +  Acetic anhydride   ->   Aspirin
```

You need **both** reactants. Having only salicylic acid gets you nothing.
This is an **AND** condition over several predecessors, and an ordinary edge
cannot express it.

The usual workaround is **flattening**: pretend the reaction above is two
separate edges, `Salicylic acid -> Aspirin` and `Acetic anhydride ->
Aspirin`. Now Dijkstra runs happily. It is also now wrong, because reaching
aspirin along either edge alone is treated as success.

The structure that *can* express it is a **directed hypergraph**, where one
connection (a *hyperedge*) joins a whole set of vertices to one vertex. The
correct algorithm over it is a **shortest B-hyperpath** search, which this
project calls **B-Path**.

## The two ways flattening fails

The program names these explicitly, because they are different problems.

**1. Impossible routes.** Dijkstra reaches the product through one reactant
and never checks the rest. In our dataset there is a reaction `R07` that
turns salicylic acid into aspirin in one cheap step — but it also needs a
restricted catalyst that cannot be bought or made. Dijkstra picks it because
it is cheap. A chemist handed that plan cannot run it.

**2. Incomplete routes.** Even when every reactant *is* obtainable, a path
is a chain: one step after another. It cannot describe two branches of a
synthesis that come together at the end. So the answer leaves out the steps
that make its own ingredients, and its cost is too low.

Measured over random networks of up to 50,000 molecules, these two together
account for **90–100%** of everything the flattened Dijkstra returns. At the
largest size, not one of its routes is usable as given. The B-Path search
returns neither kind.

## What the program produces

- A **plan**: the reactions to run, in the order to run them.
- A **cost** and a **hazard** for that plan, each shared intermediate paid
  for exactly once.
- A **Pareto front**: the handful of routes where no other route is both
  cheaper *and* cleaner, so the chemist can choose.
- **Graphviz** files to draw the route, and CSV files for charts.
- A **terminal menu** where you can type your own reactions, in names or in
  SMILES, and get all of the above immediately.

## What this project is not

It is not a chemistry toolkit. It does not know that carbon forms four
bonds, it cannot balance an equation, and it does not fully parse SMILES —
it only checks that the brackets and ring markers are consistent. The
chemistry is the setting; the content is the data structures and the
algorithms over them.

---

Next: [Glossary](02-glossary.md) — every term used in the project.
