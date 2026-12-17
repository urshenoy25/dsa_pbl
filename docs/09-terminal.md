# 9. The terminal interface

Run the program with no arguments and you get a menu:

```
╭──────────────────────────────────────────────────────────────╮
│  RETROSYNTHESIS PATHWAY OPTIMIZER                            │
│  hypergraph search over a chemical reaction network          │
╰──────────────────────────────────────────────────────────────╯
  Molecules      49  (25 purchasable)
  Reactions      34
  Makeable       45 of 49   (BFS with a queue)
  Families       6   (Union-Find)
  Hash map       98 keys in 256 buckets

   1  Plan a synthesis         all three solvers on one target
   2  Browse molecules         alphabetical, via a BST
   3  Search by prefix         via a Trie
   4  Write your own network   type reactions and solve them
   5  Boundary scenarios       T1-T5, where Dijkstra fails
   6  Benchmark                timing and memory at scale
   7  Full demo                everything, end to end
   8  About
   0  Quit
```

Each menu entry names the data structure behind it, so the summary doubles
as a tour of the project.

## The rule that shapes everything: detect the terminal

All colour and animation lives in `src/ui.c`, and the first thing it does
is ask whether anyone is actually watching:

```c
fancy = is_terminal() && getenv("NO_COLOR") == NULL;
```

When `fancy` is false — the output is piped into a file, a pager, a test,
or `grep` — then:

- every colour constant is the **empty string**, so nothing changes;
- box characters fall back to ASCII (`─` becomes `-`, `→` becomes `->`,
  `✗` becomes `!!`);
- spinners and progress bars print **nothing at all**, because transient
  progress is noise in a saved file;
- animation delays are skipped, so nothing runs slower;
- `ui_pause` does not wait, so a scripted run is not swallowed.

So this is clean, plain and fast:

```bash
./retrosyn --demo > report.txt      # no escape codes, ASCII throughout
```

and so is `make test`, which is why the unit tests are unaffected by any of
this. It is the single design rule that makes a decorated terminal UI safe
to add to a program that is also used non-interactively.

## Colour as information, not decoration

Colour always *means* something:

| Colour | Means |
|---|---|
| green | executable, makeable, the greenest route |
| yellow | incomplete, a warning, the cheapest route |
| red | impossible, an error, a molecule that cannot be made |
| cyan | step numbers, the arrow, headings |
| grey | explanations and units — things you can skip reading |

The three Dijkstra verdicts print as coloured badges, so the result is
visible before you read a word:

```
  [ IMPOSSIBLE ]  claims cost 2.60
  NO - uses a reactant that can never be made
    1. R01 Kolbe_Schmitt_Carboxylation
       Phenol + CO2 → Salicylic_Acid  (cost 1.80, hazard 1.20)
    2. R07 Aspirin_TRAP_MissingCoReactant
       Salicylic_Acid + Restricted_SuperCat_X → Aspirin  (cost 0.50, hazard 0.20)
       ✗ Restricted_SuperCat_X can never be bought or made
```

The `✗` sits on the exact reactant that breaks the route, rather than in a
summary at the end.

## Animation

Three kinds, all of them earning their place:

**Spinner** — while the three solvers run, and while the benchmark builds a
50,000-molecule network. Without it the program looks frozen.

```
  ⠹ building 50000 molecules
```

**Progress bar** — the benchmark runs 30 queries at each of four sizes, and
the largest takes a while. The bar overwrites itself and is erased when the
row is ready, so the final table is clean.

```
  50000 molecules        ████████████████████         68%
```

**Step reveal** — the lines of a synthesis plan appear one at a time, 70 ms
apart. This is the one purely presentational touch, and it is there because
a synthesis plan is a sequence: seeing the steps arrive in order makes the
order itself obvious. It costs under a second, and disappears entirely when
the output is piped.

## Menu option 4 — writing your own reactions

This is the part that makes the program a tool rather than a demo. Type
your own network, in names or in SMILES, and solve it:

```
── Write your own reactions ─────────────────────────────────
  One reaction per line. Finish with a single dot on its own line.

    buy Phenol 1.8 4.0        something you can purchase: cost, hazard
    A + B -> C @ 2.0 1.5      a reaction: cost, hazard
    Name: A + B -> C          an optional label
    CC(=O)O + CCO -> CC(=O)OCC   SMILES works too

  Start from the loaded dataset? [y/N] n

    1  buy CC(=O)O 1.0 1.8
    2  buy CCO 0.9 1.2
    3  Fischer: CC(=O)O + CCO -> CC(=O)OCC @ 2.0 3.0
    4  .

  Read 1 reaction over 3 molecules.

  Target molecule: CC(=O)OCC
```

Answering **y** to the first question loads the whole 49-molecule dataset
into the editor first, so you can add reactions to the real network instead
of starting from nothing. That round trip is what the `mol` line in
[File formats](08-formats.md) exists for.

Bad lines do not stop the rest from loading; each gets a numbered message:

```
  error line 4: no '->' in this line
  warning line 7: 'CC(=O' looks like SMILES but 1 bracket never closed
```

## Other touches that matter more than they look

**"Did you mean?"** — a mistyped target does not just fail. The program
walks back through the trie, dropping one letter at a time until something
matches, and offers the candidates:

```
  ✗ No molecule called 'Aspirn' in this network.
  Did you mean: Aspirin
```

**No screen clearing.** The menu is reprinted *under* whatever the last
action produced. An earlier version cleared the screen on every return,
which destroyed the result you had just asked for — the opposite of useful.
You can now scroll back through a whole session.

**The mispriced-but-runnable warning.** When Dijkstra's route is judged
`executable` yet still costs less than the B-Path plan, the program says so
rather than letting the two numbers sit next to each other unexplained:

```
  Dijkstra's route is runnable but its 2.90 is wrong: the same chemistry
  costs 3.90. It charges for one reactant per reaction and ignores the others.
```

## Windows

`ui_init` does two extra things there:

- turns on `ENABLE_VIRTUAL_TERMINAL_PROCESSING`, without which older
  consoles print the escape codes as literal text;
- sets the output code page to UTF-8, so the box-drawing characters and
  arrows render instead of appearing as mojibake.

Both are inside the one `#ifdef _WIN32` at the top of `ui.c`. If a console
still cannot cope, `NO_COLOR=1` gives the plain ASCII rendering.

## The ui.c interface

| Function | Does |
|---|---|
| `ui_init` | Detect the terminal, enable Windows colour, set the colour constants |
| `ui_fancy` | 1 when colour and animation are on |
| `ui_banner` | The boxed title |
| `ui_rule` | A divider, optionally captioned |
| `ui_heading` | A bold section heading |
| `ui_badge` | `[ EXECUTABLE ]` in a colour |
| `ui_key_value` | An aligned `label  value` line |
| `ui_note` | A dim explanatory line |
| `ui_error` | A red line with a cross |
| `ui_spin` / `ui_spin_tick` / `ui_spin_end` / `ui_spin_clear` | The spinner |
| `ui_progress` / `ui_progress_end` | The progress bar |
| `ui_reveal` | The small delay between plan steps |
| `ui_pause` | "press Enter to continue" (skipped when not interactive) |
| `ui_prompt` | Print a prompt and read a line; 0 at end of input |

---

Next: [Testing](10-testing.md).
