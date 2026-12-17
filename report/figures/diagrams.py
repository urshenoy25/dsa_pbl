#!/usr/bin/env python3
"""Concept and pipeline diagrams, drawn as HTML and shot with headless Chrome."""
import os
import subprocess
import sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "."

CSS = """
*{margin:0;padding:0;box-sizing:border-box}
body{background:#fff;font-family:'Noto Sans',system-ui,sans-serif;color:#1d2230}
.box{border-radius:9px;padding:11px 14px;text-align:center;border:2px solid}
.b{font-weight:700;font-size:17px}
.s{font-size:12.5px;color:#5c6572;margin-top:2px}
.buy{background:#e8f5ee;border-color:#1f7a4d}
.rxn{background:#e7eefb;border-color:#1f4e8c}
.mid{background:#fdf6e3;border-color:#9a6400}
.bad{background:#fdeceb;border-color:#b3261e}
.arrow{font-size:23px;color:#8b94a2;text-align:center;line-height:1}
"""

FLOW = """
<div style="width:760px;padding:26px">
 <div style="display:flex;gap:14px">
   <div class="box buy" style="flex:1"><div class="b">data/*.csv</div>
     <div class="s">49 molecules, 34 reactions</div></div>
   <div class="box buy" style="flex:1"><div class="b">typed by the user</div>
     <div class="s">menu option 4, names or SMILES</div></div>
 </div>
 <div class="arrow">&#9660;</div>
 <div class="box rxn"><div class="b">loader.c &nbsp;/&nbsp; rxntext.c</div>
   <div class="s">parse, validate SMILES brackets with a Stack,
     resolve every name through a Hash map</div></div>
 <div class="arrow">&#9660;</div>
 <div class="box rxn"><div class="b">graph.c &mdash; directed hypergraph</div>
   <div class="s">molecules = vertices &nbsp;|&nbsp; reactions = hyperedges
     (many reactants &rarr; one product)<br>
     adjacency lists: uses[m], makes[m] &nbsp;|&nbsp;
     reachability by BFS with a Queue &nbsp;|&nbsp; families by Union-Find</div></div>
 <div class="arrow">&#9660;</div>
 <div style="display:flex;gap:12px;align-items:stretch">
   <div class="box bad" style="flex:1"><div class="b">dijkstra.c</div>
     <div class="s">BASELINE<br>flattened graph<br>Min-heap<br><b>wrong</b></div></div>
   <div class="box mid" style="flex:1"><div class="b">bpath.c</div>
     <div class="s">PROPOSED<br>AND-gate counter<br>Min-heap<br><b>correct</b></div></div>
   <div class="box mid" style="flex:1"><div class="b">pareto.c</div>
     <div class="s">INNOVATION<br>front per molecule<br>Queue worklist<br><b>cost vs hazard</b></div></div>
 </div>
 <div class="arrow">&#9660;</div>
 <div class="box rxn"><div class="b">plan.c &mdash; build the synthesis plan</div>
   <div class="s">iterative post-order DFS with a Stack;
     a shared intermediate is paid for exactly once</div></div>
 <div class="arrow">&#9660;</div>
 <div style="display:flex;gap:12px">
   <div class="box buy" style="flex:1"><div class="b">verdict + plan</div>
     <div class="s">executable / incomplete / impossible</div></div>
   <div class="box buy" style="flex:1"><div class="b">Pareto front</div>
     <div class="s">cheapest &hellip; greenest</div></div>
   <div class="box buy" style="flex:1"><div class="b">output/</div>
     <div class="s">.dot and .csv files</div></div>
 </div>
</div>"""

CONCEPT = """
<div style="width:930px;padding:24px 20px">
 <div style="display:flex;gap:34px">
  <div style="flex:1">
   <div style="font-weight:700;font-size:17px;color:#b3261e;margin-bottom:3px">
     Ordinary graph &mdash; what Dijkstra assumes</div>
   <div style="font-size:13px;color:#5c6572;margin-bottom:16px">
     an edge joins ONE vertex to ONE vertex</div>
   <svg width="400" height="208">
    <defs><marker id="a1" markerWidth="9" markerHeight="9" refX="8" refY="3"
      orient="auto"><path d="M0,0 L0,6 L9,3 z" fill="#b3261e"/></marker></defs>
    <ellipse cx="62" cy="48" rx="52" ry="26" fill="#e8f5ee" stroke="#1f7a4d" stroke-width="2"/>
    <text x="62" y="54" text-anchor="middle" font-size="16" font-weight="700">A</text>
    <ellipse cx="62" cy="150" rx="52" ry="26" fill="#e8f5ee" stroke="#1f7a4d" stroke-width="2"/>
    <text x="62" y="156" text-anchor="middle" font-size="16" font-weight="700">B</text>
    <ellipse cx="310" cy="99" rx="56" ry="27" fill="#fdf6e3" stroke="#9a6400" stroke-width="2"/>
    <text x="310" y="105" text-anchor="middle" font-size="16" font-weight="700">C</text>
    <line x1="116" y1="56" x2="248" y2="90" stroke="#b3261e" stroke-width="2.4" marker-end="url(#a1)"/>
    <line x1="116" y1="142" x2="248" y2="108" stroke="#b3261e" stroke-width="2.4" marker-end="url(#a1)"/>
   </svg>
   <div style="background:#fdeceb;border-left:4px solid #b3261e;padding:10px 13px;
        font-size:13.5px;margin-top:6px">
     Reaching C along <b>either</b> arrow counts as success.
     So the search will happily pick a reaction whose other reactant
     can never be made.</div>
  </div>
  <div style="flex:1">
   <div style="font-weight:700;font-size:17px;color:#1f7a4d;margin-bottom:3px">
     Hyperedge &mdash; what chemistry actually is</div>
   <div style="font-size:13px;color:#5c6572;margin-bottom:16px">
     a set of reactants joins to one product</div>
   <svg width="430" height="208">
    <defs><marker id="a2" markerWidth="9" markerHeight="9" refX="8" refY="3"
      orient="auto"><path d="M0,0 L0,6 L9,3 z" fill="#1f4e8c"/></marker></defs>
    <ellipse cx="58" cy="48" rx="52" ry="26" fill="#e8f5ee" stroke="#1f7a4d" stroke-width="2"/>
    <text x="58" y="54" text-anchor="middle" font-size="16" font-weight="700">A</text>
    <ellipse cx="58" cy="150" rx="52" ry="26" fill="#e8f5ee" stroke="#1f7a4d" stroke-width="2"/>
    <text x="58" y="156" text-anchor="middle" font-size="16" font-weight="700">B</text>
    <rect x="166" y="74" width="96" height="50" rx="8" fill="#e7eefb"
      stroke="#1f4e8c" stroke-width="2"/>
    <text x="214" y="95" text-anchor="middle" font-size="13" font-weight="700">reaction</text>
    <text x="214" y="112" text-anchor="middle" font-size="12" fill="#5c6572">AND</text>
    <ellipse cx="360" cy="99" rx="56" ry="27" fill="#fdf6e3" stroke="#9a6400" stroke-width="2"/>
    <text x="360" y="105" text-anchor="middle" font-size="16" font-weight="700">C</text>
    <line x1="110" y1="56" x2="160" y2="84" stroke="#1f4e8c" stroke-width="2.4" marker-end="url(#a2)"/>
    <line x1="110" y1="142" x2="160" y2="114" stroke="#1f4e8c" stroke-width="2.4" marker-end="url(#a2)"/>
    <line x1="262" y1="99" x2="298" y2="99" stroke="#1f4e8c" stroke-width="2.4" marker-end="url(#a2)"/>
   </svg>
   <div style="background:#e8f5ee;border-left:4px solid #1f7a4d;padding:10px 13px;
        font-size:13.5px;margin-top:6px">
     The reaction fires only when <b>every</b> reactant is ready.
     B-Path enforces this with a counter that reaches zero exactly once.</div>
  </div>
 </div>
</div>"""


def shoot(html, name, width):
    page = f"<!doctype html><meta charset='utf-8'><style>{CSS}</style>{html}"
    tmp = os.path.join(OUT, name + ".html")
    png = os.path.join(OUT, name + ".png")
    open(tmp, "w", encoding="utf-8").write(page)
    subprocess.run(["google-chrome", "--headless", "--disable-gpu",
                    "--hide-scrollbars", "--force-device-scale-factor=2",
                    f"--window-size={width},2200", "--screenshot=" + png,
                    "file://" + os.path.abspath(tmp)],
                   check=True, capture_output=True)
    from PIL import Image
    im = Image.open(png).convert("RGB")
    w, h = im.size
    last = 0
    for y in range(h - 1, 0, -1):
        if im.crop((0, y, w, y + 1)).getcolors(w) != [(w, (255, 255, 255))]:
            last = y
            break
    im.crop((0, 0, w, min(h, last + 26))).save(png)
    os.remove(tmp)
    print(png, Image.open(png).size)


if __name__ == "__main__":
    shoot(FLOW, "fig_pipeline", 760)
    shoot(CONCEPT, "fig_concept", 930)
