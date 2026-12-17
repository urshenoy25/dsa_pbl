# 8. File formats

Three ways the program reads a network, plus what it writes out.

---

## 8.1 CSV — the curated dataset

Read by `src/loader.c`. Two files.

### `data/molecules.csv`

```
smiles,name,purchasable,buy_cost,buy_hazard
Oc1ccccc1,Phenol,1,1.8,4.0
CC(=O)Oc1ccccc1C(=O)O,Aspirin,0,0.0,0.0
```

| Column | Meaning |
|---|---|
| `smiles` | the molecule written as SMILES |
| `name` | a readable name; used if present, otherwise the SMILES |
| `purchasable` | 1 if it can be bought, 0 otherwise |
| `buy_cost` | price when purchasable |
| `buy_hazard` | how nasty it is to handle, 0 = harmless |

Every molecule is registered in the hash map under **both** its SMILES and
its name, which is why 49 molecules give 98 keys and why either form works
as a target.

### `data/reactions.csv`

```
rxn_id,name,reactants,product,reaction_cost,green_hazard,yield_pct,solvent_class
R01,Kolbe_Schmitt,Oc1ccccc1;O=C=O,O=C(O)c1ccccc1O,1.8,1.2,85,Water
```

| Column | Meaning |
|---|---|
| `rxn_id` | short id, becomes part of the reaction's display name |
| `name` | readable name |
| `reactants` | **semicolon-separated**; each a name or a SMILES |
| `product` | one molecule |
| `reaction_cost` | cost of running the step |
| `green_hazard` | environmental cost of the step |
| anything after | ignored — `yield_pct` and `solvent_class` are documentation |

Semicolon separates reactants because comma is the CSV separator and both
commas and plus signs occur inside chemical names and SMILES.

### What the reader handles

- **Quoted fields** — `"2,6-Dimethylaniline"` keeps its comma; `""` inside
  quotes is a literal quote.
- **CRLF** — files edited on Windows load unchanged.
- **Blank lines and `#` comments** — skipped.
- **A header row** — always skipped.

### What it rejects

An unknown molecule in `reactions.csv` is a hard error naming the file, the
line and the offending text. In a curated dataset an unrecognised name is a
typo, and silently inventing a molecule would hide it. The text format
below makes the opposite choice, deliberately.

---

## 8.2 Reaction text — what you type

Read and written by `src/rxntext.c`. This is the format menu option 4 uses.

### The three kinds of line

```
# comments start with a hash and are ignored

mol Phenol Oc1ccccc1                  a molecule with both a name and a SMILES
buy Phenol 1.8 4.0                    something purchasable: cost, hazard
Kolbe: Phenol + CO2 -> Salicylic_Acid @ 1.8 1.2       a reaction
```

**`mol <name> [SMILES]`** introduces a molecule and gives it a second
identifier. Both then work as lookups. This is what lets a network survive
being written out and read back without losing its SMILES.

**`buy <molecule> [cost] [hazard]`** marks a molecule purchasable. With two
numbers they are cost and hazard; with one, it is the cost; with none, cost
defaults to 1.0 and hazard to 0. The name may contain spaces — the numbers
are only taken from the end if they really parse as numbers.

**Anything else is a reaction.**

```
A + B -> C                 defaults to @ 1.0 1.0
A + B -> C @ 2.5           cost 2.5, hazard defaults to 1.0
A + B -> C @ 2.5 0.4       cost 2.5, hazard 0.4
Name: A + B -> C @ 2.5 0.4 with a label
A + B >> C                 ">>" is accepted as well as "->"
```

Unnamed reactions are labelled `R1`, `R2`, … automatically.

### Molecules appear by being used

Any molecule the parser has not seen is created on the spot as a
**non-purchasable intermediate**. You can type a brand-new network with no
declarations at all and it will work — only the `buy` lines are really
needed, to say where the search can start.

### The parsing problem: SMILES shares our punctuation

`+`, `-`, `@` and `:` are all meaningful in SMILES:

| Character | In our syntax | In SMILES |
|---|---|---|
| `+` | separates reactants | charge, as in `[NH4+]` |
| `@` | introduces the costs | chirality, as in `[C@H]` |
| `-` | part of the `->` arrow | a single bond |
| `:` | ends a reaction label | aromatic bond, atom maps `[CH3:1]` |

The rule is **depth-zero scanning**: a separator only counts when it is
outside every `(` and `[`.

```c
static char *find_outside_brackets(char *s, char c) {
    int depth = 0;
    for (; *s; s++) {
        if (*s == '(' || *s == '[') depth++;
        else if (*s == ')' || *s == ']') depth -= (depth > 0);
        else if (*s == c && depth == 0) return s;
    }
    return NULL;
}
```

So this parses exactly as intended:

```
[NH4+] + C[C@H](N)C -> Product @ 1.0 1.0
```

Two reactants, cost 1.0, hazard 1.0 — the `+` inside `[NH4+]` and the `@`
inside `[C@H]` are left alone. There is a unit test for precisely this.

The label rule needs one extra guard: `Name:` is only treated as a label if
the text before the colon contains none of `+=#>`. That prevents an atom map
like `[CH3:1]` at the start of a line from being read as a label.

### Errors and warnings

Bad lines are skipped, not fatal — the rest of the network still loads, so
one typo does not blank the screen. Each produces a note with a line number:

- **error** — the line was rejected (`no '->' in this line`)
- **warning** — accepted, but something looked odd (`'CC(=O' looks like
  SMILES but 1 bracket never closed`)

Errors print in red and warnings in amber, each with its line number.

---

## 8.3 SMILES

**SMILES** writes a molecule as one line of text. The program does not
understand chemistry, but it does check the structure of the string.

### Enough SMILES to read the dataset

| Written | Means |
|---|---|
| `C`, `N`, `O`, `S`, `Cl` | atoms; carbon, nitrogen, oxygen, sulfur, chlorine |
| `CC` | two carbons bonded — adjacency implies a bond |
| `=`, `#` | double bond, triple bond: `O=C=O` is CO₂ |
| `(...)` | a branch: `CC(=O)O` is acetic acid |
| lowercase `c`, `n`, `o` | aromatic atoms |
| `c1ccccc1` | a ring: the `1`s mark where it closes — benzene |
| `[NH4+]` | an unusual atom: charge, explicit hydrogens |
| `[C@H]` | chirality, which way the bonds point in 3D |
| `.` | separate fragments, as in a salt |

Worked example — aspirin, `CC(=O)Oc1ccccc1C(=O)O`:

```
C              a methyl carbon
C(=O)          a carbon double-bonded to oxygen
O              linking oxygen          -> that is the acetyl ester
c1ccccc1       a benzene ring
C(=O)O         a carboxylic acid on the ring
```

### What `smiles_check` verifies

Three things, all structural:

1. **Brackets balance and nest correctly** — with a `Stack`.
2. **Ring digits pair up** — each digit outside `[ ]` must appear an even
   number of times, so `c1ccccc` is rejected.
3. **Only legal SMILES characters** are used.

It also counts atoms roughly, for display.

It does **not** check valence, that elements exist, or that the molecule is
chemically sensible. `CCCCCCCC` passes and is a real molecule; `CFCFCF`
passes and is nonsense. Real validation needs a chemistry toolkit; what is
here catches the mistakes people actually make while typing.

### Telling SMILES from a name — `smiles_looks_like`

Before warning that something is broken SMILES, the program has to be sure
it *is* SMILES. This is harder than it looks, because chemical names use the
same punctuation:

```
1-(4-Isobutylphenyl)ethanol        a name: parentheses and hyphens
CC(C)Cc1ccc(C(C)C=O)cc1            SMILES: parentheses and letters
```

Two tests must both pass:

1. **Structural** — contains `(`, `)`, `[`, `]`, `=` or `#`, or a run of
   lowercase letters (an aromatic chain).
2. **Organic subset** — every letter outside `[ ]` must spell an atom from
   `B C N O P S F Cl Br I` or their lowercase aromatic forms.

The second test is what does the work. `1-(4-Isobutylphenyl)ethanol`
contains a `u`, which is not an element in the organic subset, so it is a
name. `4-Hydroxyacetophenone` contains a `y`. `Ketene` starts with `K`.
Meanwhile `CC(=O)O`, `c1ccccc1` and `[NH4+]` all pass.

Without this test the program flagged half the dataset's names as broken
SMILES — an actual bug, and now covered by tests.

---

## 8.4 What the program writes

| File | Written by | Contents |
|---|---|---|
| `output/<target>_bpath.dot` | `export_dot` | the B-Path plan as a Graphviz graph |
| `output/<target>_dijkstra.dot` | `export_dot` | Dijkstra's route, missing molecules in red |
| `output/<target>_pareto.csv` | `pareto_export_csv` | `route,cost,hazard,steps,final_reaction` |
| `output/benchmark.csv` | `benchmark_run` | sizes, timings, verdict rates, memory |
| `output/*.png` | `viz/plot_results.py` | rendered graphs and charts |

Target names are passed through `safe_filename`, which keeps letters,
digits and `-` and turns everything else into `_`, so a SMILES target cannot
produce an illegal filename.

---

Next: [The terminal interface](09-terminal.md).
