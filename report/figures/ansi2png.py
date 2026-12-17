#!/usr/bin/env python3
"""Turn captured ANSI terminal output into a crisp PNG via headless Chrome."""
import html
import os
import re
import subprocess
import sys

PALETTE = {
    "31": "#f05050", "32": "#3fb950", "33": "#d7a21a", "34": "#6a9fe8",
    "36": "#39c5cf", "90": "#8b949e",
}
BG = "#11151c"
FG = "#d7dde5"


def ansi_to_html(text):
    out = []
    open_spans = 0
    i = 0
    for part in re.split(r"(\033\[[0-9;]*m)", text):
        if part.startswith("\033["):
            codes = part[2:-1].split(";")
            for c in codes:
                c = c or "0"
                if c == "0":
                    out.append("</span>" * open_spans)
                    open_spans = 0
                elif c == "1":
                    out.append('<span style="font-weight:700">')
                    open_spans += 1
                elif c == "2":
                    out.append('<span style="opacity:.62">')
                    open_spans += 1
                elif c in PALETTE:
                    out.append('<span style="color:%s">' % PALETTE[c])
                    open_spans += 1
        else:
            out.append(html.escape(part))
    out.append("</span>" * open_spans)
    return "".join(out)


def render(src_txt, out_png, width=0, title="retrosyn"):
    # newline="" keeps the \r characters: without it Python's universal
    # newline handling turns them into \n and every spinner frame survives
    # as its own line.
    raw = open(src_txt, encoding="utf-8", errors="replace", newline="").read()
    raw = raw.replace("\r\n", "\n")
    # A spinner or progress bar rewrites its line with \r; keep only what the
    # user would finally have seen, instead of every frame stacked up.
    raw = "\n".join(line.rsplit("\r", 1)[-1] for line in raw.split("\n"))
    raw = "\n".join(l for l in raw.split("\n") if l.strip() != "\033[K")
    raw = re.sub(r"\033\[[0-9]*K", "", raw)          # line-erase
    raw = re.sub(r"\033\[\?[0-9;]*[a-zA-Z]", "", raw)
    raw = re.sub(r"\033\][^\007]*\007", "", raw)
    raw = raw.rstrip() + "\n"
    body = ansi_to_html(raw)

    if not width:
        plain = re.sub(r"\033\[[0-9;]*m", "", raw)
        longest = max((len(l) for l in plain.split("\n")), default=60)
        width = int(longest * 8.14) + 92      # padding + borders

    page = f"""<!doctype html><meta charset="utf-8"><style>
 *{{margin:0;padding:0;box-sizing:border-box}}
 body{{background:#0a0d12;padding:26px;font-family:'Adwaita Mono','Noto Sans Mono',monospace}}
 .win{{background:{BG};border-radius:9px;overflow:hidden;
      box-shadow:0 10px 34px rgba(0,0,0,.55);border:1px solid #232a35}}
 .bar{{background:#1b212b;padding:9px 13px;display:flex;align-items:center;gap:7px;
      border-bottom:1px solid #262e3a}}
 .dot{{width:11px;height:11px;border-radius:50%}}
 .t{{color:#9aa4b2;font-size:12.5px;margin-left:9px}}
 pre{{color:{FG};font-size:13.5px;line-height:1.45;padding:15px 17px;
     white-space:pre;overflow:hidden}}
</style>
<div class="win">
 <div class="bar"><div class="dot" style="background:#ff5f57"></div>
  <div class="dot" style="background:#febc2e"></div>
  <div class="dot" style="background:#28c840"></div>
  <div class="t">{html.escape(title)}</div></div>
 <pre>{body}</pre></div>"""

    # Chrome captures exactly the window, so the window must fit the text.
    n_lines = raw.count("\n") + 2
    height = int(n_lines * 19.6) + 150

    tmp_html = out_png + ".html"
    open(tmp_html, "w", encoding="utf-8").write(page)
    subprocess.run([
        "google-chrome", "--headless", "--disable-gpu", "--hide-scrollbars",
        "--force-device-scale-factor=2", f"--window-size={width},{height}",
        "--screenshot=" + out_png,
        "file://" + os.path.abspath(tmp_html),
    ], check=True, capture_output=True)

    # crop away the empty space below the window
    from PIL import Image
    im = Image.open(out_png).convert("RGB")
    bg = im.getpixel((2, 2))
    bbox = None
    for y in range(im.height - 1, 0, -1):
        row = im.crop((0, y, im.width, y + 1)).getcolors(im.width)
        if not (len(row) == 1 and row[0][1] == bg):
            bbox = (0, 0, im.width, min(im.height, y + 28))
            break
    if bbox:
        im.crop(bbox).save(out_png)
    os.remove(tmp_html)
    print(out_png, Image.open(out_png).size)


if __name__ == "__main__":
    render(sys.argv[1], sys.argv[2],
           int(sys.argv[3]) if len(sys.argv) > 3 else 1180,
           sys.argv[4] if len(sys.argv) > 4 else "retrosyn")
