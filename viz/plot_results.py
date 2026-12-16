#!/usr/bin/env python3
"""
viz/plot_results.py — Visualization script for the Retrosynthesis Pathway Optimizer.

Generates:
  1. High-DPI Graphviz PNG renders of synthesis DAG .dot files (dot -Tpng -Gdpi=300)
  2. Side-by-side T1 Dijkstra Trap vs. B-Path comparison (output/T1_comparison.png)
  3. 1x3 Multi-panel Pharmaceutical Pareto Front figure (output/pharma_pareto_panel.png)
     for Aspirin, Paracetamol, and Ibuprofen, plus individual Pareto plots
  4. Runtime scaling chart (if output/benchmark.csv exists)

Requirements: graphviz (system `dot`), matplotlib, numpy
"""

import csv
import glob
import math
import os
import shutil
import subprocess
import sys

try:
    import matplotlib.pyplot as plt
    import matplotlib.image as mpimg
    import numpy as np
    HAS_MPL = True
except ImportError:
    HAS_MPL = False
    print("[WARNING] matplotlib not found. Plots will be skipped.")
    print("          Install with: pip install matplotlib numpy")

REPO_ROOT  = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
OUTPUT_DIR = os.path.join(REPO_ROOT, "output")
os.makedirs(OUTPUT_DIR, exist_ok=True)


# ── 1. Render .dot files to high-DPI PNG via Graphviz ─────────────────────
def render_dot_files():
    """Convert .dot files in output/ to PNG using Graphviz `dot -Tpng -Gdpi=300`."""
    print("\n[VIZ] Rendering .dot files via Graphviz (dot -Tpng -Gdpi=300)...")
    dot_bin = shutil.which("dot")
    if not dot_bin:
        print("  [ERROR] Graphviz `dot` executable not found on PATH.")
        return

    dot_files = sorted(glob.glob(os.path.join(OUTPUT_DIR, "*.dot")))
    if not dot_files:
        print("  No .dot files found in output/. Run `./retrosyn --demo` first.")
        return

    for dot_file in dot_files:
        png_file = dot_file[:-4] + ".png"
        try:
            subprocess.run(
                [dot_bin, "-Tpng", "-Gdpi=300", dot_file, "-o", png_file],
                check=True,
                capture_output=True,
                text=True,
            )
            print(f"  [OK] {os.path.basename(png_file)}")
        except subprocess.CalledProcessError as exc:
            print(f"  [FAIL] dot failed on {os.path.basename(dot_file)}: {exc.stderr.strip()}")


# ── Helper: load Pareto and dominated CSV pairs ───────────────────────────
def _load_pareto_csv(path):
    pts = []
    if not path or not os.path.exists(path):
        return pts
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            pts.append((float(row["economic_cost"]), float(row["green_hazard"])))
    return pts


def _pick_extreme_indices(sorted_pts):
    """Return (cheapest_idx, balanced_idx, greenest_idx) for sorted Pareto points."""
    n = len(sorted_pts)
    if n == 0:
        return (None, None, None)
    cheapest_idx = 0
    greenest_idx = min(range(n), key=lambda i: (sorted_pts[i][1], sorted_pts[i][0]))
    if n < 3:
        return (cheapest_idx, None, greenest_idx)

    # Knee / balanced point: closest in normalized (cost, hazard) space to utopia (0, 0)
    xs = [p[0] for p in sorted_pts]
    ys = [p[1] for p in sorted_pts]
    x_span = max(xs) - min(xs) or 1.0
    y_span = max(ys) - min(ys) or 1.0
    candidates = [i for i in range(n) if i not in (cheapest_idx, greenest_idx)]
    balanced_idx = min(
        candidates,
        key=lambda i: ((xs[i] - min(xs)) / x_span) ** 2 + ((ys[i] - min(ys)) / y_span) ** 2,
    )
    return (cheapest_idx, balanced_idx, greenest_idx)


DRUG_EXTREME_LABELS = {
    "Aspirin":     ("Cheapest / Industrial",     "Balanced", "Greenest / Catalytic"),
    "Paracetamol": ("Cheapest / Nitrobenzene",   "Balanced", "Greenest / Hoechst-Celanese"),
    "Ibuprofen":   ("Cheapest / Boots 6-step",   "Balanced", "Greenest / BHC 3-step"),
}


def _draw_pareto_axis(ax, pareto_pts, dom_pts, title, show_ylabel=True,
                      extreme_labels=("Cheapest / Industrial", "Balanced", "Greenest / Catalytic")):
    """Plot a single Pareto front + dominated candidates on `ax` with non-overlapping labels."""
    if dom_pts:
        dx_pts = [p[0] for p in dom_pts]
        dy_pts = [p[1] for p in dom_pts]
        ax.scatter(
            dx_pts, dy_pts,
            c="grey", marker="x", s=70, alpha=0.55, linewidths=1.5,
            zorder=2, label="Dominated routes",
        )

    pts = sorted(pareto_pts, key=lambda p: (p[0], -p[1]))
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]

    # Step-line connecting Pareto frontier
    if len(xs) > 1:
        stair_x, stair_y = [xs[0]], [ys[0]]
        for i in range(1, len(xs)):
            stair_x.extend([xs[i], xs[i]])
            stair_y.extend([ys[i - 1], ys[i]])
        ax.plot(
            stair_x, stair_y,
            color="navy", linestyle="--", linewidth=1.6, alpha=0.65,
            zorder=3, label="Pareto frontier",
        )

    ax.scatter(
        xs, ys,
        c="navy", s=110, edgecolors="white", linewidths=1.2,
        zorder=5, label="Pareto-optimal routes",
    )

    # Set padded axis bounds BEFORE placing offset annotations so labels stay inside spines
    all_x = xs + [p[0] for p in dom_pts]
    all_y = ys + [p[1] for p in dom_pts]
    x_min, x_max = min(all_x), max(all_x)
    y_min, y_max = min(all_y), max(all_y)
    x_span = max(x_max - x_min, 2.0)
    y_span = max(y_max - y_min, 2.0)

    ax.set_xlim(x_min - 0.14 * x_span, x_max + 0.24 * x_span)
    ax.set_ylim(y_min - 0.28 * y_span, y_max + 0.26 * y_span)

    cheap_idx, bal_idx, green_idx = _pick_extreme_indices(pts)
    cheap_lbl, bal_lbl, green_lbl = extreme_labels

    if cheap_idx is not None:
        ax.annotate(
            cheap_lbl,
            xy=pts[cheap_idx],
            xytext=(14, 10),
            textcoords="offset points",
            ha="left",
            va="bottom",
            fontsize=8.5,
            fontweight="bold",
            color="#b91c1c",
            bbox=dict(boxstyle="round,pad=0.3", fc="white", ec="#b91c1c", alpha=0.94, lw=1.0),
            arrowprops=dict(arrowstyle="->", color="#b91c1c", lw=1.1, shrinkA=0, shrinkB=5),
            zorder=7,
        )

    if bal_idx is not None:
        ax.annotate(
            bal_lbl,
            xy=pts[bal_idx],
            xytext=(14, 14),
            textcoords="offset points",
            ha="left",
            va="bottom",
            fontsize=8.5,
            fontweight="bold",
            color="#1e40af",
            bbox=dict(boxstyle="round,pad=0.3", fc="white", ec="#1e40af", alpha=0.94, lw=1.0),
            arrowprops=dict(arrowstyle="->", color="#1e40af", lw=1.1, shrinkA=0, shrinkB=5),
            zorder=7,
        )

    if green_idx is not None and green_idx != cheap_idx:
        ax.annotate(
            green_lbl,
            xy=pts[green_idx],
            xytext=(-12, -22),
            textcoords="offset points",
            ha="right",
            va="top",
            fontsize=8.5,
            fontweight="bold",
            color="#15803d",
            bbox=dict(boxstyle="round,pad=0.3", fc="white", ec="#15803d", alpha=0.94, lw=1.0),
            arrowprops=dict(arrowstyle="->", color="#15803d", lw=1.1, shrinkA=0, shrinkB=5),
            zorder=7,
        )

    ax.set_title(title, fontsize=12, fontweight="bold", pad=10)
    ax.set_xlabel("Economic Cost (arbitrary units)", fontsize=10.5)
    if show_ylabel:
        ax.set_ylabel("Green Hazard Score (toxicity + E-factor)", fontsize=10.5)
    ax.grid(True, linestyle="--", alpha=0.35)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)


# ── 2. 1x3 Multi-Panel Pharmaceutical Pareto Figure + Single Plots ────────
def _ensure_pharma_dataset_csvs(drugs):
    """Generate missing <drug>_pareto.csv / <drug>_dominated.csv if ./retrosyn exists."""
    bin_path = os.path.join(REPO_ROOT, "retrosyn")
    mol_csv  = os.path.join(REPO_ROOT, "data", "molecules.csv")
    rxn_csv  = os.path.join(REPO_ROOT, "data", "reactions.csv")
    if not (os.path.exists(bin_path) and os.path.exists(mol_csv) and os.path.exists(rxn_csv)):
        return
    for drug in drugs:
        p_csv = os.path.join(OUTPUT_DIR, f"{drug}_pareto.csv")
        if not os.path.exists(p_csv):
            subprocess.run(
                [bin_path, "--dataset", mol_csv, rxn_csv, drug],
                cwd=REPO_ROOT,
                capture_output=True,
                text=True,
            )


def plot_pharma_pareto_panel():
    """Generate the 1x3 multi-panel figure output/pharma_pareto_panel.png."""
    if not HAS_MPL:
        return

    drugs = ["Aspirin", "Paracetamol", "Ibuprofen"]
    _ensure_pharma_dataset_csvs(drugs)

    panels = []
    for drug in drugs:
        p_csv = os.path.join(OUTPUT_DIR, f"{drug}_pareto.csv")
        d_csv = os.path.join(OUTPUT_DIR, f"{drug}_dominated.csv")
        p_pts = _load_pareto_csv(p_csv)
        d_pts = _load_pareto_csv(d_csv)
        if not p_pts:
            print(f"\n[VIZ] Missing Pareto CSV for {drug} ({p_csv}) — skipping 1x3 panel.")
            return
        panels.append((drug, p_pts, d_pts))

    fig, axes = plt.subplots(1, 3, figsize=(17.5, 5.6), constrained_layout=True)
    fig.suptitle(
        "Multi-Objective Retrosynthesis Pareto Fronts: Economic Cost vs. Green Hazard",
        fontsize=14,
        fontweight="bold",
    )

    for idx, (ax, (drug, p_pts, d_pts)) in enumerate(zip(axes, panels)):
        _draw_pareto_axis(
            ax,
            p_pts,
            d_pts,
            title=f"{drug} ({len(p_pts)} Pareto, {len(d_pts)} Dominated)",
            show_ylabel=(idx == 0),
            extreme_labels=DRUG_EXTREME_LABELS.get(
                drug, ("Cheapest / Industrial", "Balanced", "Greenest / Catalytic")
            ),
        )
        ax.legend(loc="upper right", fontsize=8.5, framealpha=0.92)

    out_path = os.path.join(OUTPUT_DIR, "pharma_pareto_panel.png")
    fig.savefig(out_path, dpi=220, bbox_inches="tight", pad_inches=0.2)
    plt.close(fig)
    print(f"\n[VIZ] Saved 1x3 Pareto panel to {out_path}")


def plot_pareto_front():
    """Plot individual Pareto fronts (output/pareto_front.png and output/<target>_pareto.png)."""
    if not HAS_MPL:
        return

    pareto_files = sorted(glob.glob(os.path.join(OUTPUT_DIR, "*_pareto.csv")))
    if not pareto_files:
        print(f"\n[VIZ] No *_pareto.csv files found in {OUTPUT_DIR}.")
        return

    for csv_path in pareto_files:
        base = os.path.basename(csv_path)
        prefix = base[:-len("_pareto.csv")]
        dom_path = os.path.join(OUTPUT_DIR, f"{prefix}_dominated.csv")
        p_pts = _load_pareto_csv(csv_path)
        d_pts = _load_pareto_csv(dom_path)
        if not p_pts:
            continue

        if prefix == "pharma":
            out_path = os.path.join(OUTPUT_DIR, "pareto_front.png")
            title = "Aspirin (Demo) — Economic Cost vs. Green Hazard"
        else:
            out_path = os.path.join(OUTPUT_DIR, f"{prefix}_pareto.png")
            title = f"{prefix} — Economic Cost vs. Green Hazard"

        fig, ax = plt.subplots(figsize=(8.2, 5.8), constrained_layout=True)
        _draw_pareto_axis(
            ax,
            p_pts,
            d_pts,
            title=title,
            show_ylabel=True,
            extreme_labels=DRUG_EXTREME_LABELS.get(
                prefix, ("Cheapest / Industrial", "Balanced", "Greenest / Catalytic")
            ),
        )
        ax.legend(loc="upper right", fontsize=9.5, framealpha=0.92)
        fig.savefig(out_path, dpi=200, bbox_inches="tight", pad_inches=0.2)
        plt.close(fig)
        print(f"  [OK] {os.path.basename(out_path)}")


# ── 3. Height-matched Side-by-Side DAG Comparisons ────────────────────────
def _stitch_side_by_side(left_path, right_path, suptitle,
                         left_title, left_color,
                         right_title, right_color,
                         out_path, fig_width=14.0):
    """Stitch two rendered PNGs side-by-side at equal vertical height with tight padding."""
    img_left  = mpimg.imread(left_path)
    img_right = mpimg.imread(right_path)

    h1, w1 = img_left.shape[:2]
    h2, w2 = img_right.shape[:2]
    aspect1 = w1 / max(h1, 1)
    aspect2 = w2 / max(h2, 1)

    # Size figure height to match combined image height + title band (eliminates blank gap)
    img_band_h = (fig_width * 0.94) / max(aspect1 + aspect2, 0.1)
    title_band_h = 0.95
    fig_height = img_band_h + title_band_h

    fig, axes = plt.subplots(
        1, 2,
        figsize=(fig_width, fig_height),
        gridspec_kw={"width_ratios": [aspect1, aspect2], "wspace": 0.05},
    )
    fig.suptitle(suptitle, fontsize=13, fontweight="bold",
                 y=1.0 - (0.14 / fig_height))

    panels = [
        (axes[0], img_left,  left_title,  left_color),
        (axes[1], img_right, right_title, right_color),
    ]
    for ax, img, title, color in panels:
        ax.imshow(img)
        ax.set_title(title, fontsize=10.5, fontweight="bold", color=color, pad=6)
        ax.axis("off")

    top_frac = max(0.35, min(0.84, img_band_h / fig_height))
    fig.subplots_adjust(left=0.01, right=0.99, bottom=0.02, top=top_frac)
    fig.savefig(out_path, dpi=300, bbox_inches="tight", pad_inches=0.10)
    plt.close(fig)
    print(f"  [OK] Comparison saved to {out_path}")


def plot_dag_comparison():
    """Combine rendered T1_dijkstra.png and T1_bpath.png side-by-side at matched height."""
    if not HAS_MPL:
        return

    left_path  = os.path.join(OUTPUT_DIR, "T1_dijkstra.png")
    right_path = os.path.join(OUTPUT_DIR, "T1_bpath.png")
    if not (os.path.exists(left_path) and os.path.exists(right_path)):
        print("\n[VIZ] DAG comparison: missing T1_dijkstra.png or T1_bpath.png.")
        return

    _stitch_side_by_side(
        left_path,
        right_path,
        suptitle="T1: The Dijkstra Trap — Flattened Graph vs. B-Path Hypergraph",
        left_title="Baseline: Flattened Dijkstra\n(CHEMICALLY INVALID — Missing Co-Reactant X)",
        left_color="#b91c1c",
        right_title="Proposed: B-Path Hyperpath Solver\n(VALID — All AND-Node Reactants Satisfied)",
        right_color="#15803d",
        out_path=os.path.join(OUTPUT_DIR, "T1_comparison.png"),
        fig_width=14.0,
    )


def plot_ibuprofen_comparison():
    """Render and stitch Boots 6-step vs. BHC 3-step Ibuprofen DAGs side-by-side."""
    if not HAS_MPL:
        return

    left_dot  = os.path.join(OUTPUT_DIR, "ibuprofen_boots.dot")
    right_dot = os.path.join(OUTPUT_DIR, "ibuprofen_bhc.dot")
    left_png  = os.path.join(OUTPUT_DIR, "ibuprofen_boots.png")
    right_png = os.path.join(OUTPUT_DIR, "ibuprofen_bhc.png")

    if not (os.path.exists(left_dot) and os.path.exists(right_dot)):
        bin_path = os.path.join(REPO_ROOT, "retrosyn")
        mol_csv  = os.path.join(REPO_ROOT, "data", "molecules.csv")
        rxn_csv  = os.path.join(REPO_ROOT, "data", "reactions.csv")
        if os.path.exists(bin_path) and os.path.exists(mol_csv) and os.path.exists(rxn_csv):
            subprocess.run(
                [bin_path, "--dataset", mol_csv, rxn_csv, "Ibuprofen"],
                cwd=REPO_ROOT, capture_output=True, text=True,
            )

    dot_bin = shutil.which("dot")
    if dot_bin:
        for d, p in [(left_dot, left_png), (right_dot, right_png)]:
            if os.path.exists(d) and not os.path.exists(p):
                subprocess.run([dot_bin, "-Tpng", "-Gdpi=300", d, "-o", p],
                               check=True, capture_output=True, text=True)

    if not (os.path.exists(left_png) and os.path.exists(right_png)):
        print("\n[VIZ] Ibuprofen comparison: missing ibuprofen_boots.png or ibuprofen_bhc.png.")
        return

    _stitch_side_by_side(
        left_png,
        right_png,
        suptitle="Ibuprofen Industrial Routes: Traditional Boots vs. Green Catalytic BHC",
        left_title="Cheapest: Boots Process (5 Steps, Cost=18.30, Hazard=45.30)",
        left_color="#b91c1c",
        right_title="Greenest: BHC Catalytic Process (3 Steps, Cost=20.90, Hazard=14.80 — 67% Lower Hazard)",
        right_color="#15803d",
        out_path=os.path.join(OUTPUT_DIR, "ibuprofen_comparison.png"),
        fig_width=18.0,
    )


# ── 4. Dual-panel benchmark chart (Runtime + Validity Audit) ──────────────
def plot_runtime_scaling():
    """Plot dual-panel benchmark chart from output/benchmark_results.csv."""
    if not HAS_MPL:
        return

    csv_path = os.path.join(OUTPUT_DIR, "benchmark_results.csv")
    if not os.path.exists(csv_path):
        print("\n[VIZ] benchmark_results.csv not found — skipping benchmark chart.")
        return

    ns, dtimes, btimes, dinv, bval = [], [], [], [], []
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            ns.append(int(row["n_edges"]))
            dtimes.append(float(row["dijkstra_ms"]))
            btimes.append(float(row["bpath_ms"]))
            dinv.append(float(row["dijkstra_invalid_pct"]))
            bval.append(float(row["bpath_valid_pct"]))

    if not ns:
        return

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14.5, 5.5), constrained_layout=True)
    fig.suptitle(
        "Multi-Reactant Hypergraph Benchmark: Runtime Scaling & Chemical Validity",
        fontsize=14,
        fontweight="bold",
    )

    # Left panel: Runtime scaling
    x = np.array(ns, dtype=float)
    ax1.plot(x, dtimes, "o-", color="#d97706", linewidth=2, markersize=7,
             label="Flattened Dijkstra")
    ax1.plot(x, btimes, "s-", color="navy", linewidth=2, markersize=7,
             label="B-Path Hyperpath")

    base_ref = x[0] * math.log2(max(x[0], 2.0))
    scale = btimes[0] / (base_ref if base_ref > 0 else 1.0)
    ref = np.array([n * math.log2(max(n, 2.0)) * scale for n in x])
    ax1.plot(x, ref, "k--", alpha=0.45, linewidth=1.4, label=r"$O((V + \Sigma|T(e)|)\log V)$ ref")

    ax1.set_xlabel("Number of Hyperedges (N)", fontsize=11)
    ax1.set_ylabel("Mean Runtime per Query (ms)", fontsize=11)
    ax1.set_title("Runtime Scaling (20 Random Targets / Size)", fontsize=12, fontweight="bold")
    ax1.legend(loc="upper left", fontsize=9.5, framealpha=0.92)
    ax1.grid(True, linestyle="--", alpha=0.35)
    ax1.spines["top"].set_visible(False)
    ax1.spines["right"].set_visible(False)

    # Right panel: Chemically Valid Route Rate (%) for BOTH solvers
    dval = [max(0.0, 100.0 - x) for x in dinv]
    idx = np.arange(len(ns))
    width = 0.36
    bars_d = ax2.bar(idx - width / 2, dval, width, color="#dc2626", alpha=0.88,
                     label="Flattened Dijkstra Valid (%)")
    bars_b = ax2.bar(idx + width / 2, bval, width, color="#15803d", alpha=0.88,
                     label="B-Path Valid (%)")

    for bar in bars_d:
        h = bar.get_height()
        ax2.annotate(f"{h:.0f}%",
                     xy=(bar.get_x() + bar.get_width() / 2, h),
                     xytext=(0, 3), textcoords="offset points",
                     ha="center", va="bottom", fontsize=8.5, fontweight="bold", color="#991b1b")
    for bar in bars_b:
        h = bar.get_height()
        ax2.annotate(f"{h:.0f}%",
                     xy=(bar.get_x() + bar.get_width() / 2, h),
                     xytext=(0, 3), textcoords="offset points",
                     ha="center", va="bottom", fontsize=8.5, fontweight="bold", color="#166534")

    ax2.set_xticks(idx)
    ax2.set_xticklabels([str(n) for n in ns], fontsize=10)
    ax2.set_xlabel("Number of Hyperedges (N)", fontsize=11)
    ax2.set_ylabel("Chemically Valid Route Rate (%)", fontsize=11)
    ax2.set_ylim(0, 120)
    ax2.set_title("Chemically Valid Route Rate (%): Dijkstra vs. B-Path", fontsize=12, fontweight="bold")
    ax2.legend(loc="upper right", fontsize=9, framealpha=0.92)
    ax2.grid(True, axis="y", linestyle="--", alpha=0.35)
    ax2.spines["top"].set_visible(False)
    ax2.spines["right"].set_visible(False)

    out_bench = os.path.join(OUTPUT_DIR, "benchmark_results.png")
    out_scale = os.path.join(OUTPUT_DIR, "runtime_scaling.png")
    fig.savefig(out_bench, dpi=220, bbox_inches="tight", pad_inches=0.2)
    fig.savefig(out_scale, dpi=220, bbox_inches="tight", pad_inches=0.2)
    plt.close(fig)
    print(f"  [OK] Benchmark dual-panel chart saved to {out_bench} (and runtime_scaling.png)")


# ── 5. Space Complexity Proof (CSR Hypergraph vs. Dense V x V Matrix) ─────
def plot_space_complexity():
    """Plot CSR Hypergraph vs. Dense double[V][V] memory usage from benchmark_results.csv."""
    if not HAS_MPL:
        return

    csv_path = os.path.join(OUTPUT_DIR, "benchmark_results.csv")
    if not os.path.exists(csv_path):
        return

    ns, csr_kb, dense_kb, sav_pct = [], [], [], []
    with open(csv_path, newline="") as f:
        reader = csv.DictReader(f)
        if not reader.fieldnames or "csr_kb" not in reader.fieldnames:
            return
        for row in reader:
            ns.append(int(row["n_edges"]))
            csr_kb.append(float(row["csr_kb"]))
            dense_kb.append(float(row["dense_matrix_kb"]))
            sav_pct.append(float(row["memory_savings_pct"]))

    if not ns:
        return

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14.0, 5.2), constrained_layout=True)
    fig.suptitle(
        "Space Complexity Proof: Sparse CSR Hypergraph vs. Dense Adjacency Matrix",
        fontsize=14, fontweight="bold",
    )

    x = np.array(ns, dtype=float)
    ax1.plot(x, dense_kb, "o--", color="#dc2626", linewidth=2, markersize=7,
             label=r"Dense Matrix $O(V^2)$ (KB)")
    ax1.plot(x, csr_kb, "s-", color="navy", linewidth=2.2, markersize=7,
             label=r"CSR Hypergraph $O(V + E + \Sigma|T(e)|)$ (KB)")
    ax1.set_yscale("log")
    ax1.set_xlabel("Number of Hyperedges (N)", fontsize=11)
    ax1.set_ylabel("Memory Footprint (KB, log scale)", fontsize=11)
    ax1.set_title("Memory Footprint Scaling", fontsize=12, fontweight="bold")
    ax1.legend(loc="upper left", fontsize=9.5, framealpha=0.92)
    ax1.grid(True, which="both", linestyle="--", alpha=0.35)
    ax1.spines["top"].set_visible(False)
    ax1.spines["right"].set_visible(False)

    idx = np.arange(len(ns))
    bars = ax2.bar(idx, sav_pct, width=0.52, color="#15803d", alpha=0.88,
                   label="CSR Memory Savings (%)")
    for bar in bars:
        h = bar.get_height()
        ax2.annotate(f"{h:.1f}%",
                     xy=(bar.get_x() + bar.get_width() / 2, h),
                     xytext=(0, 3), textcoords="offset points",
                     ha="center", va="bottom", fontsize=9, fontweight="bold", color="#166534")
    ax2.set_xticks(idx)
    ax2.set_xticklabels([str(n) for n in ns], fontsize=10)
    ax2.set_xlabel("Number of Hyperedges (N)", fontsize=11)
    ax2.set_ylabel("Memory Savings vs. Dense Matrix (%)", fontsize=11)
    ax2.set_ylim(0, 115)
    ax2.set_title("Space Savings via Forward/Backward Star CSR", fontsize=12, fontweight="bold")
    ax2.grid(True, axis="y", linestyle="--", alpha=0.35)
    ax2.spines["top"].set_visible(False)
    ax2.spines["right"].set_visible(False)

    out_path = os.path.join(OUTPUT_DIR, "space_complexity.png")
    fig.savefig(out_path, dpi=220, bbox_inches="tight", pad_inches=0.2)
    plt.close(fig)
    print(f"  [OK] Space complexity chart saved to {out_path}")


# ── 6. Monte Carlo Cost Sensitivity Chart ─────────────────────────────────
def plot_sensitivity_results():
    """Plot Monte Carlo +/-15% cost perturbation results from output/sensitivity_results.csv."""
    if not HAS_MPL:
        return

    csv_path = os.path.join(OUTPUT_DIR, "sensitivity_results.csv")
    if not os.path.exists(csv_path):
        print("\n[VIZ] sensitivity_results.csv not found — skipping sensitivity chart.")
        return

    targets, base_c, min_c, max_c, stab = [], [], [], [], []
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            targets.append(row["target"])
            base_c.append(float(row["baseline_dag_cost"]))
            min_c.append(float(row["min_dag_cost"]))
            max_c.append(float(row["max_dag_cost"]))
            stab.append(float(row["route_stability_pct"]))

    if not targets:
        return

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13.5, 5.0), constrained_layout=True)
    fig.suptitle(
        "Monte Carlo Robustness Audit (100 Trials, ±15% Reaction Cost Perturbation)",
        fontsize=14, fontweight="bold",
    )

    idx = np.arange(len(targets))
    bars = ax1.bar(idx, stab, width=0.48, color="navy", alpha=0.88)
    for bar in bars:
        h = bar.get_height()
        ax1.annotate(f"{h:.1f}%",
                     xy=(bar.get_x() + bar.get_width() / 2, h),
                     xytext=(0, 3), textcoords="offset points",
                     ha="center", va="bottom", fontsize=9.5, fontweight="bold", color="navy")
    ax1.set_xticks(idx)
    ax1.set_xticklabels(targets, fontsize=10.5)
    ax1.set_ylabel("Optimal Route Stability (%)", fontsize=11)
    ax1.set_ylim(0, 115)
    ax1.set_title("Baseline DAG Optimal Route Stability", fontsize=12, fontweight="bold")
    ax1.grid(True, axis="y", linestyle="--", alpha=0.35)
    ax1.spines["top"].set_visible(False)
    ax1.spines["right"].set_visible(False)

    lower_err = [max(0.0, b - lo) for b, lo in zip(base_c, min_c)]
    upper_err = [max(0.0, hi - b) for b, hi in zip(base_c, max_c)]
    ax2.errorbar(
        idx, base_c, yerr=[lower_err, upper_err],
        fmt="o", color="#15803d", ecolor="#374151", elinewidth=2.2,
        capsize=7, markersize=9, zorder=5, label="Baseline DAG Cost (Min–Max Range)",
    )
    for i, (b, lo, hi) in enumerate(zip(base_c, min_c, max_c)):
        ax2.annotate(f"{b:.2f}\n[{lo:.2f}, {hi:.2f}]",
                     xy=(i, hi), xytext=(0, 7), textcoords="offset points",
                     ha="center", va="bottom", fontsize=8.5, fontweight="bold", color="#1f2937")
    ax2.set_xticks(idx)
    ax2.set_xticklabels(targets, fontsize=10.5)
    ax2.set_ylabel("True Convergent DAG Cost", fontsize=11)
    ax2.set_ylim(0, max(max_c) * 1.28)
    ax2.set_title("DAG Cost Bounds Under ±15% Perturbation", fontsize=12, fontweight="bold")
    ax2.legend(loc="upper left", fontsize=9, framealpha=0.92)
    ax2.grid(True, axis="y", linestyle="--", alpha=0.35)
    ax2.spines["top"].set_visible(False)
    ax2.spines["right"].set_visible(False)

    out_path = os.path.join(OUTPUT_DIR, "sensitivity_results.png")
    fig.savefig(out_path, dpi=220, bbox_inches="tight", pad_inches=0.2)
    plt.close(fig)
    print(f"  [OK] Sensitivity chart saved to {out_path}")


# ── Main ──────────────────────────────────────────────────────────────────
if __name__ == "__main__":
    print("╔════════════════════════════════════════════════╗")
    print("║  Retrosynthesis Optimizer — Visualization      ║")
    print("╚════════════════════════════════════════════════╝")

    render_dot_files()
    plot_dag_comparison()
    plot_ibuprofen_comparison()
    plot_pharma_pareto_panel()
    plot_pareto_front()
    plot_runtime_scaling()
    plot_space_complexity()
    plot_sensitivity_results()

    print("\n[VIZ] Done. All outputs saved to output/")
