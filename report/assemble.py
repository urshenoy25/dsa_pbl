#!/usr/bin/env python3
"""Unpack the template, replace the front matter, append the chapters, rezip."""
import html
import os
import re
import shutil
import subprocess
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build import (GUIDE, OUT, STUDENTS, TEMPLATE, TITLE, TITLE_SHORT, WORK,
                   _images, caption, h1, h2, para, run)
import content

W = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"


def unpack():
    if os.path.isdir(WORK):
        shutil.rmtree(WORK)
    with zipfile.ZipFile(TEMPLATE) as z:
        z.extractall(WORK)


def paragraphs(doc):
    return re.findall(r"<w:p\b[^>]*>.*?</w:p>|<w:p\b[^>]*/>", doc, re.S)


def text_of(p):
    return html.unescape("".join(re.findall(r"<w:t[^>]*>(.*?)</w:t>", p, re.S)))


def set_text(p, new):
    """Replace the text of a paragraph, keeping its first run's formatting."""
    runs = re.findall(r"<w:r\b[^>]*>.*?</w:r>", p, re.S)
    keep = None
    for r in runs:
        if "<w:t" in r:
            keep = r
            break
    if keep is None:
        return p
    body = re.sub(r"<w:t[^>]*>.*?</w:t>",
                  '<w:t xml:space="preserve">%s</w:t>' % html.escape(new, quote=False),
                  keep, count=1, flags=re.S)
    first = p.index(runs[0])
    last = p.rindex(runs[-1]) + len(runs[-1])
    return p[:first] + body + p[last:]


def replace_paragraph_text(doc, index_map):
    """index_map: {paragraph index -> new text or None to blank it}"""
    paras = paragraphs(doc)
    out = doc
    for idx in sorted(index_map, reverse=True):
        old = paras[idx]
        new = set_text(old, index_map[idx]) if index_map[idx] is not None else \
            set_text(old, "")
        start = out.rindex(old) if out.count(old) == 1 else None
        if start is None:
            # not unique: locate by scanning the live list
            live = paragraphs(out)
            start = out.index(live[idx])
            old = live[idx]
        out = out[:start] + new + out[start + len(old):]
    return out


def toc_block(pages):
    """Table-of-contents paragraphs with dot leaders and page numbers."""
    out = []
    for level, label, anchor in content.toc_entries():
        pg = pages.get(anchor or label, "")
        tabs = ('<w:tabs><w:tab w:val="right" w:leader="dot" w:pos="8930"/>'
                "</w:tabs>")
        ppr = (f'<w:pPr>{tabs}<w:spacing w:before="0" w:after="60" '
               f'w:line="240" w:lineRule="auto"/>'
               f'<w:ind w:left="{360 if level else 0}"/>'
               f'<w:jc w:val="left"/></w:pPr>')
        r = run(label, bold=(level == 0), size=22)
        r += ('<w:r><w:rPr><w:rFonts w:ascii="Times New Roman" '
              'w:hAnsi="Times New Roman"/><w:sz w:val="22"/></w:rPr>'
              '<w:tab/></w:r>')
        r += run(str(pg) if pg else "", bold=(level == 0), size=22)
        out.append(f"<w:p>{ppr}{r}</w:p>")
    return "".join(out)


def build(pages=None):
    unpack()
    path = os.path.join(WORK, "word", "document.xml")
    doc = open(path, encoding="utf-8").read()
    paras = paragraphs(doc)

    # The template highlights its placeholders in yellow; the filled-in
    # document should not look like a form.
    doc = re.sub(r"<w:highlight[^/]*/>", "", doc)
    paras = paragraphs(doc)

    # ---- front matter -------------------------------------------------
    edits = {3: TITLE}
    names = [s[0] for s in STUDENTS]
    usns = [s[1] for s in STUDENTS]
    # paragraphs 9..16 alternate Student / USN for four students
    slots = [(9, 10), (11, 12), (13, 14), (15, 16)]
    for i, (np_, up) in enumerate(slots):
        edits[np_] = names[i] if i < len(names) else ""
        edits[up] = usns[i] if i < len(usns) else ""
    edits[18] = GUIDE
    edits[19] = "Assistant Professor, Department of Computer Science and Engineering"

    cert = ("Certified that the project work titled " + TITLE_SHORT +
            " is carried out by " +
            ", ".join(f"{n} ({u})" for n, u in STUDENTS[:-1]) +
            f", and {STUDENTS[-1][0]} ({STUDENTS[-1][1]})" +
            " who are bonafide students of RV College of Engineering, "
            "Bengaluru, in partial fulfilment for the award of degree of "
            "Bachelor of Engineering in Computer Science and Engineering of "
            "the Visvesvaraya Technological University, Belagavi during the "
            "academic year 2026-2027. It is certified that all "
            "corrections/suggestions indicated for the Internal Assessment "
            "have been incorporated in the report deposited in the "
            "departmental library. The report has been approved as it "
            "satisfies the academic requirements in respect of experiential "
            "learning work prescribed by the institution for the said degree.")
    edits[32] = cert

    for i, p_ in enumerate(paras):
        t = text_of(p_)
        if "Guide Name:" in t:
            edits[i] = " Guide Name: " + GUIDE
        if t.strip().startswith("We, <Student Names>"):
            edits[i] = ("We, " + ", ".join(n for n, _ in STUDENTS[:-1]) +
                        " and " + STUDENTS[-1][0] + ", students of Third "
                        "semester B.E., department of Computer Science and "
                        "Engineering, RV College of Engineering, Bengaluru, "
                        "hereby declare that the Experiential Learning (Lab) "
                        "work titled ‘" + TITLE_SHORT + "’ has been "
                        "carried out by us and submitted in partial "
                        "fulfilment for the award of degree of Bachelor of "
                        "Engineering in Computer Science and Engineering "
                        "during the academic year 2026-27.")
        if t.strip() == "1. NAME 1 (USN)":
            edits[i] = "1. " + STUDENTS[0][0] + " (" + STUDENTS[0][1] + ")"
    doc = replace_paragraph_text(doc, edits)

    # ---- declaration signature list -----------------------------------
    paras = paragraphs(doc)
    for i, p_ in enumerate(paras):
        if text_of(p_).strip().startswith("1. " + STUDENTS[0][0]):
            extra = "".join(
                para(run(f"{n}. {STUDENTS[n-1][0]} ({STUDENTS[n-1][1]})"),
                     align="left", after=200, line=240)
                for n in range(2, len(STUDENTS) + 1))
            doc = doc.replace(p_, p_ + extra, 1)
            break

    # ---- abstract -------------------------------------------------------
    paras = paragraphs(doc)
    start = end = None
    for i, p_ in enumerate(paras):
        t = text_of(p_).strip()
        if t.startswith("(One page only"):
            start = i
        if t.startswith("Paragraph 4:"):
            end = i
    abstract = "".join(para(run(t), align="both", after=140)
                       for t in content.ABSTRACT)
    first = doc.index(paras[start])
    last = doc.index(paras[end]) + len(paras[end])
    doc = doc[:first] + abstract + doc[last:]

    # ---- table of contents ---------------------------------------------
    # Anchor on "Page No" and "Appendix", never on the word "Abstract":
    # that also matches the Abstract heading, which would delete the
    # abstract inserted just above.
    paras = paragraphs(doc)
    after_pageno = end = None
    for i, p_ in enumerate(paras):
        t = text_of(p_).strip()
        if t.startswith("Page No"):
            after_pageno = i
        if t.startswith("Appendix: Draft Paper"):
            end = i
    assert after_pageno is not None and end is not None and end > after_pageno
    first = doc.index(paras[after_pageno]) + len(paras[after_pageno])
    last = doc.index(paras[end]) + len(paras[end])
    doc = doc[:first] + toc_block(pages or {}) + doc[last:]

    # ---- body: replace the trailing "References" stub -------------------
    paras = paragraphs(doc)
    stub = None
    for p_ in paras:
        if text_of(p_).strip() == "References":
            stub = p_
    body = content.body()
    at = doc.rindex(stub)
    doc = doc[:at] + body + doc[at + len(stub):]

    open(path, "w", encoding="utf-8").write(doc)

    # ---- images: copy files and add relationships -----------------------
    rels_path = os.path.join(WORK, "word", "_rels", "document.xml.rels")
    rels = open(rels_path, encoding="utf-8").read()
    add = ""
    for rid, name, src in _images:
        shutil.copy(src, os.path.join(WORK, "word", "media", name))
        add += (f'<Relationship Id="{rid}" Type="{W}/image" '
                f'Target="media/{name}"/>')
    rels = rels.replace("</Relationships>", add + "</Relationships>")
    open(rels_path, "w", encoding="utf-8").write(rels)

    ct_path = os.path.join(WORK, "[Content_Types].xml")
    ct = open(ct_path, encoding="utf-8").read()
    if 'Extension="png"' not in ct:
        ct = ct.replace("<Types ", '<Types ', 1).replace(
            "</Types>", '<Default Extension="png" ContentType="image/png"/></Types>')
        open(ct_path, "w", encoding="utf-8").write(ct)

    if os.path.exists(OUT):
        os.remove(OUT)
    subprocess.run(["zip", "-XrDyq", OUT, "."], cwd=WORK, check=True)
    return OUT


def page_map(docx_path):
    """Render, then find which page each chapter heading landed on."""
    out_dir = os.path.dirname(docx_path)
    pdf = docx_path[:-5] + ".pdf"
    if os.path.exists(pdf):
        os.remove(pdf)
    subprocess.run(["soffice", "--headless", "--convert-to", "pdf",
                    "--outdir", out_dir, docx_path],
                   check=True, capture_output=True, timeout=600)
    txt = subprocess.run(["pdftotext", "-layout", pdf, "-"],
                         check=True, capture_output=True, text=True).stdout
    pages = txt.split("\f")
    flat = [" ".join(p.split()) for p in pages]

    # The contents page lists every heading, so searching must start after
    # it. Identify it by its dot leaders rather than by a title string.
    toc_page = max((i for i, f in enumerate(flat) if f.count("....") >= 5),
                   default=0)

    found = {}
    for i, f in enumerate(flat):
        if "Planning how to manufacture" in f:
            found["Abstract"] = "i"
            break

    for w in [a or l for _, l, a in content.toc_entries()]:
        if w == "Abstract":
            continue
        key = " ".join(w.split())
        for i in range(toc_page + 1, len(flat)):
            if key in flat[i]:
                found[w] = i + 1
                break
    return found, len(pages)


if __name__ == "__main__":
    build()
    pages, n = page_map(OUT)
    print("pass 1:", n, "pages;", len(pages), "headings located")
    _images.clear()
    build(pages)
    pages2, n2 = page_map(OUT)
    print("pass 2:", n2, "pages")
    print("TOC:", {k: pages.get(k) for _, k, a in
                   [(0, (a or l), a) for _, l, a in content.toc_entries()]
                   if k})
