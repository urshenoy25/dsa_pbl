# Documentation

Everything about the Retrosynthesis Pathway Optimizer: what the project
does, why it is built the way it is, what every term means, and what every
function in the code is for.

Read them in order the first time. Each page stands on its own afterwards.

| # | Page | What it covers |
|---|---|---|
| 1 | [Overview](01-overview.md) | The problem, the chemistry you need, and the one idea the project proves |
| 2 | [Glossary](02-glossary.md) | Every term used anywhere in the project, defined plainly |
| 3 | [Architecture](03-architecture.md) | How the files fit together and how data flows through them |
| 4 | [Data structures](04-data-structures.md) | All nine structures: how each works, its cost, and why it is here |
| 5 | [The hypergraph model](05-hypergraph.md) | Why a normal graph cannot express chemistry |
| 6 | [Algorithms](06-algorithms.md) | Dijkstra, B-Path and Pareto, walked through step by step |
| 7 | [Plans and costs](07-plans-and-costs.md) | Tree cost vs. plan cost, and why they differ |
| 8 | [File formats](08-formats.md) | CSV, the reaction text format, SMILES |
| 9 | [The terminal interface](09-terminal.md) | The menu, colour, animation, and writing your own reactions |
| 10 | [Testing](10-testing.md) | The scenarios, the unit tests and the benchmark |
| 11 | [Function reference](11-function-reference.md) | Every public function, one line each |
| 12 | [Design decisions](12-design-decisions.md) | Each choice, the alternatives, and why they were rejected |

## The project in one paragraph

Given a molecule you want to make and a list of chemical reactions, the
program finds a way to build it from chemicals you can buy, reports what it
costs and how hazardous it is, and offers the trade-off between the cheap
route and the clean one. It does this three times with three different
algorithms in order to demonstrate that the obvious one — shortest path —
is wrong for this problem, and to show what the correct algorithm looks
like.

## The shortest possible summary

A chemical reaction needs **all** of its ingredients at the same time.
A path through a graph only ever arrives from **one** direction. That
mismatch is the whole project: it is why a reaction network is a
*hypergraph*, why Dijkstra returns routes a chemist cannot run, and why the
B-Path algorithm exists.
