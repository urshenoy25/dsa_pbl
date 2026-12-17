#!/usr/bin/env python3
"""Draw pictures from the files the C program writes into output/.

  *.dot          -> *.png   synthesis graphs (needs Graphviz 'dot' on PATH)
  *_pareto.csv   -> *_pareto.png   cost vs. hazard trade-off
  benchmark.csv  -> benchmark.png  running time and memory

Run the program first (e.g. `retrosyn --demo`), then: python viz/plot_results.py
Works on Windows, Linux and macOS. Needs: pip install matplotlib
"""
import csv
import shutil
import subprocess
from pathlib import Path

OUTPUT = Path(__file__).resolve().parent.parent / "output"


def read_csv(path):
    with open(path, newline="") as f:
        return list(csv.DictReader(f))


def render_dot_files():
    dot = shutil.which("dot")
    files = sorted(OUTPUT.glob("*.dot"))
    if not dot:
        print("Graphviz 'dot' not found - skipping %d .dot files." % len(files))
        return
    for f in files:
        png = f.with_suffix(".png")
        subprocess.run([dot, "-Tpng", "-Gdpi=150", str(f), "-o", str(png)], check=False)
        print("saved", png.name)


def plot_pareto_fronts(plt):
    for path in sorted(OUTPUT.glob("*_pareto.csv")):
        rows = read_csv(path)
        if not rows:
            continue
        cost = [float(r["cost"]) for r in rows]
        hazard = [float(r["hazard"]) for r in rows]
        target = path.stem.replace("_pareto", "")

        fig, ax = plt.subplots(figsize=(7, 5))
        ax.plot(cost, hazard, "o-", color="tab:green", markersize=8)
        for i, r in enumerate(rows):
            ax.annotate(r["final_reaction"], (cost[i], hazard[i]),
                        textcoords="offset points", xytext=(6, 6), fontsize=8)
        ax.set_title("Pareto front for %s" % target)
        ax.set_xlabel("Cost (lower is cheaper)")
        ax.set_ylabel("Hazard (lower is greener)")
        ax.grid(True, linestyle="--", alpha=0.4)
        fig.tight_layout()
        out = OUTPUT / ("%s_pareto.png" % target)
        fig.savefig(out, dpi=150)
        plt.close(fig)
        print("saved", out.name)


def plot_benchmark(plt):
    path = OUTPUT / "benchmark.csv"
    if not path.exists():
        print("benchmark.csv not found - run `retrosyn --benchmark` first.")
        return
    rows = read_csv(path)
    n = [int(r["molecules"]) for r in rows]

    fig, (left, right) = plt.subplots(1, 2, figsize=(12, 4.5))
    left.plot(n, [float(r["dijkstra_ms"]) for r in rows], "o-", label="Flattened Dijkstra")
    left.plot(n, [float(r["bpath_ms"]) for r in rows], "s-", label="B-Path")
    left.set_title("Average time per query")
    left.set_xlabel("Molecules")
    left.set_ylabel("Milliseconds")
    left.legend()
    left.grid(True, linestyle="--", alpha=0.4)

    right.plot(n, [float(r["adjlist_kb"]) for r in rows], "o-", label="Adjacency lists")
    right.plot(n, [float(r["matrix_kb"]) for r in rows], "s-", label="Incidence matrix")
    right.set_yscale("log")
    right.set_title("Memory to store the network")
    right.set_xlabel("Molecules")
    right.set_ylabel("KB (log scale)")
    right.legend()
    right.grid(True, linestyle="--", alpha=0.4)

    fig.tight_layout()
    fig.savefig(OUTPUT / "benchmark.png", dpi=150)
    plt.close(fig)
    print("saved benchmark.png")


def main():
    if not OUTPUT.exists():
        print("No output/ folder yet - run the program first.")
        return
    render_dot_files()
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib not installed - run: pip install matplotlib")
        return
    plot_pareto_fronts(plt)
    plot_benchmark(plt)


if __name__ == "__main__":
    main()
