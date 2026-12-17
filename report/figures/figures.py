#!/usr/bin/env python3
"""Figures for the report and the poster, drawn from the real output files."""
import csv
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

OUT = sys.argv[1] if len(sys.argv) > 1 else "."
DATA = "/home/shield44/Documents/projects/dsa_pbl/output"

INK = "#1d2230"
GREY = "#6b7280"
GREEN = "#1f7a4d"
RED = "#b3261e"
AMBER = "#9a6400"
BLUE = "#1f4e8c"

plt.rcParams.update({
    "font.size": 11, "axes.edgecolor": "#c9cfd8", "axes.labelcolor": INK,
    "text.color": INK, "xtick.color": GREY, "ytick.color": GREY,
    "axes.titleweight": "bold", "figure.dpi": 200,
})


def rows(path):
    with open(os.path.join(DATA, path), newline="") as f:
        return list(csv.DictReader(f))


def style(ax):
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    ax.grid(True, linestyle="--", alpha=.35, color="#c9cfd8")
    ax.set_axisbelow(True)


# --- 1. Correctness: what fraction of Dijkstra's answers are unusable -------
def correctness():
    r = rows("benchmark.csv")
    n = [f"{int(x['molecules']):,}" for x in r]
    imp = [float(x["dijkstra_impossible_pct"]) for x in r]
    inc = [float(x["dijkstra_incomplete_pct"]) for x in r]
    ok = [100 - a - b for a, b in zip(imp, inc)]

    fig, ax = plt.subplots(figsize=(7.2, 4.0))
    ax.bar(n, imp, label="impossible - uses a reactant that cannot exist",
           color=RED, width=.6)
    ax.bar(n, inc, bottom=imp, label="incomplete - missing steps, cost too low",
           color=AMBER, width=.6)
    ax.bar(n, ok, bottom=[a + b for a, b in zip(imp, inc)],
           label="usable as returned", color="#cfd6de", width=.6)
    for i, (a, b) in enumerate(zip(imp, inc)):
        ax.text(i, a / 2, f"{a:.0f}%", ha="center", va="center",
                color="white", fontweight="bold")
        ax.text(i, a + b / 2, f"{b:.0f}%", ha="center", va="center",
                color="white", fontweight="bold")
    ax.set_ylabel("share of the routes Dijkstra returned (%)")
    ax.set_xlabel("molecules in the network")
    ax.set_title("Flattened Dijkstra: 90-100% of answers are unusable")
    ax.set_ylim(0, 100)
    ax.legend(fontsize=8.5, loc="lower left", framealpha=.95)
    style(ax)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "fig_correctness.png"))
    plt.close(fig)


# --- 2. Runtime and memory --------------------------------------------------
def scaling():
    r = rows("benchmark.csv")
    n = [int(x["molecules"]) for x in r]
    fig, (a1, a2) = plt.subplots(1, 2, figsize=(11, 4.0))

    a1.plot(n, [float(x["dijkstra_ms"]) for x in r], "o-", color=RED,
            label="flattened Dijkstra (wrong)")
    a1.plot(n, [float(x["bpath_ms"]) for x in r], "s-", color=GREEN,
            label="B-Path (correct)")
    a1.set_title("Time per query")
    a1.set_xlabel("molecules")
    a1.set_ylabel("milliseconds")
    a1.legend(fontsize=9)
    style(a1)

    a2.plot(n, [float(x["adjlist_kb"]) / 1024 for x in r], "o-", color=GREEN,
            label="adjacency lists")
    a2.plot(n, [float(x["matrix_kb"]) / 1024 for x in r], "s-", color=RED,
            label="incidence matrix")
    a2.set_yscale("log")
    a2.set_title("Memory to store the network")
    a2.set_xlabel("molecules")
    a2.set_ylabel("MB (log scale)")
    a2.annotate("3.6 GB", xy=(n[-1], float(r[-1]["matrix_kb"]) / 1024),
                xytext=(-58, -2), textcoords="offset points", color=RED,
                fontweight="bold", fontsize=9)
    a2.annotate("5.7 MB", xy=(n[-1], float(r[-1]["adjlist_kb"]) / 1024),
                xytext=(-58, -4), textcoords="offset points", color=GREEN,
                fontweight="bold", fontsize=9)
    a2.legend(fontsize=9)
    style(a2)

    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "fig_scaling.png"))
    plt.close(fig)


# --- 3. The Pareto front for aspirin ---------------------------------------
def pareto():
    r = rows("Aspirin_pareto.csv")
    cost = [float(x["cost"]) for x in r]
    haz = [float(x["hazard"]) for x in r]

    fig, ax = plt.subplots(figsize=(7.2, 4.6))
    ax.plot(cost, haz, "-", color=GREEN, lw=2, zorder=2)
    ax.scatter(cost, haz, s=90, color=GREEN, zorder=3, edgecolor="white", lw=1.5)
    for c, h, row in zip(cost, haz, r):
        name = row["final_reaction"].split(" ", 1)[-1].replace("Aspirin_", "")
        ax.annotate(name, (c, h), textcoords="offset points", xytext=(9, 7),
                    fontsize=8.5, color=INK)
    ax.scatter([cost[0]], [haz[0]], s=190, facecolor="none", edgecolor=AMBER,
               lw=2, zorder=4)
    ax.scatter([cost[-1]], [haz[-1]], s=190, facecolor="none", edgecolor=BLUE,
               lw=2, zorder=4)
    ax.annotate("cheapest", (cost[0], haz[0]), textcoords="offset points",
                xytext=(10, -16), color=AMBER, fontweight="bold", fontsize=9)
    ax.annotate("greenest", (cost[-1], haz[-1]), textcoords="offset points",
                xytext=(-20, -22), color=BLUE, fontweight="bold", fontsize=9)
    ax.set_xlabel("economic cost  (lower is cheaper)")
    ax.set_ylabel("hazard score  (lower is greener)")
    ax.set_title("Aspirin: six routes, none beaten on both objectives")
    ax.set_xlim(min(cost) - 2, max(cost) + 6)
    ax.set_ylim(min(haz) - 2, max(haz) + 3)
    style(ax)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "fig_pareto.png"))
    plt.close(fig)


# --- 4. Tree cost vs plan cost ---------------------------------------------
def convergent():
    labels = ["T5 scenario", "Convergent API\n(real dataset)"]
    tree = [14.0, 36.2]
    plan = [9.0, 24.3]
    x = range(len(labels))
    fig, ax = plt.subplots(figsize=(6.0, 4.0))
    ax.bar([i - .18 for i in x], tree, width=.34, color="#cfd6de",
           label="tree cost (search adds reactants up)")
    ax.bar([i + .18 for i in x], plan, width=.34, color=GREEN,
           label="plan cost (shared intermediate paid once)")
    for i, (t, p) in enumerate(zip(tree, plan)):
        ax.text(i - .18, t + .5, f"{t:.1f}", ha="center", fontsize=9.5)
        ax.text(i + .18, p + .5, f"{p:.1f}", ha="center", fontsize=9.5,
                fontweight="bold", color=GREEN)
        ax.text(i, max(t, p) + 3.0, f"-{100*(t-p)/t:.0f}%", ha="center",
                fontsize=10, fontweight="bold", color=BLUE)
    ax.set_xticks(list(x))
    ax.set_xticklabels(labels)
    ax.set_ylabel("cost")
    ax.set_title("Convergent routes: double counting removed")
    ax.set_ylim(0, 44)
    ax.legend(fontsize=8.5)
    style(ax)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "fig_convergent.png"))
    plt.close(fig)


if __name__ == "__main__":
    correctness()
    scaling()
    pareto()
    convergent()
    print("figures written to", OUT)
