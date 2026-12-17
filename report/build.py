#!/usr/bin/env python3
"""Fill the department report template with the Retrosynthesis project."""
import html
import os
import re
import shutil
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
SHOTS = os.path.join(os.path.dirname(HERE), "shots")
TEMPLATE = "/home/shield44/Downloads/DSA_EL_Initial Pages.docx"
WORK = os.path.join(HERE, "unpacked")
OUT = os.path.join(HERE, "DSA_EL_Report_Retrosynthesis.docx")

TITLE = ("Retrosynthesis Pathway Optimizer: Shortest B-Hyperpath Search "
         "over a Chemical Reaction Network")
TITLE_SHORT = "Retrosynthesis Pathway Optimizer"

STUDENTS = [("Thejas K S", "1RZ25CS189"),
            ("Ujwal Ballal", "1RZ25CS193"),
            ("U Rohan H Shenoy", "1RZ25CS192")]
GUIDE = "<<GUIDE NAME>>"        # the one field still to be filled in
GUIDE_AFFIL = "Department of Computer Science and Engineering"

TNR = ('<w:rFonts w:ascii="Times New Roman" w:hAnsi="Times New Roman" '
       'w:cs="Times New Roman"/>')
MONO = '<w:rFonts w:ascii="Consolas" w:hAnsi="Consolas" w:cs="Consolas"/>'


def esc(t):
    return html.escape(t, quote=False)


def run(text, bold=False, italic=False, size=24, mono=False, color=None):
    rpr = "<w:rPr>" + (MONO if mono else TNR)
    if bold:
        rpr += "<w:b/>"
    if italic:
        rpr += "<w:i/>"
    if color:
        rpr += f'<w:color w:val="{color}"/>'
    rpr += f'<w:sz w:val="{size}"/><w:szCs w:val="{size}"/></w:rPr>'
    return f'<w:r>{rpr}<w:t xml:space="preserve">{esc(text)}</w:t></w:r>'


def para(runs, align="both", after=120, before=0, line=276, ind=0, keep=False):
    ppr = "<w:pPr>"
    if keep:
        ppr += "<w:keepNext/>"
    ppr += f'<w:spacing w:before="{before}" w:after="{after}" w:line="{line}" w:lineRule="auto"/>'
    if ind:
        ppr += f'<w:ind w:left="{ind}"/>'
    ppr += f'<w:jc w:val="{align}"/></w:pPr>'
    return f"<w:p>{ppr}{runs}</w:p>"


def p(text, **kw):
    return para(run(text), **kw)


def h1(text, number=None):
    label = f"Chapter {number}: {text}" if number else text
    # Order inside w:pPr is schema-enforced: keepNext precedes pageBreakBefore.
    ppr = ('<w:pPr><w:keepNext/><w:pageBreakBefore/>'
           '<w:spacing w:before="0" w:after="240"/>'
           '<w:jc w:val="left"/><w:outlineLvl w:val="0"/></w:pPr>')
    return f"<w:p>{ppr}{run(label, bold=True, size=32)}</w:p>"


def h2(text):
    ppr = ('<w:pPr><w:keepNext/><w:spacing w:before="260" w:after="110"/>'
           '<w:jc w:val="left"/><w:outlineLvl w:val="1"/></w:pPr>')
    return f"<w:p>{ppr}{run(text, bold=True, size=26)}</w:p>"


def h3(text):
    ppr = ('<w:pPr><w:keepNext/><w:spacing w:before="180" w:after="80"/>'
           '<w:jc w:val="left"/><w:outlineLvl w:val="2"/></w:pPr>')
    return f"<w:p>{ppr}{run(text, bold=True, size=24)}</w:p>"


def bullets(items, ind=360):
    out = []
    for it in items:
        bold_head = ""
        body = it
        if it.startswith("**"):
            head, body = it[2:].split("**", 1)
            bold_head = run(head, bold=True)
        runs = run("•  ") + bold_head + run(body)
        out.append(para(runs, align="both", after=60, ind=ind))
    return "".join(out)


def code(text, size=17):
    """A boxed monospace block."""
    out = []
    lines = text.strip("\n").split("\n")
    for i, line in enumerate(lines):
        borders = '<w:pBdr>'
        borders += '<w:left w:val="single" w:sz="18" w:space="6" w:color="C9CFD8"/>'
        borders += '</w:pBdr>'
        ppr = (f'<w:pPr><w:keepNext/>{borders}'
               f'<w:spacing w:before="{60 if i == 0 else 0}" '
               f'w:after="{90 if i == len(lines) - 1 else 0}" w:line="240" '
               f'w:lineRule="auto"/><w:ind w:left="340"/>'
               f'<w:jc w:val="left"/></w:pPr>')
        out.append(f"<w:p>{ppr}{run(line if line else ' ', mono=True, size=size)}</w:p>")
    return "".join(out)


def caption(text):
    ppr = ('<w:pPr><w:spacing w:before="60" w:after="220"/>'
           '<w:jc w:val="center"/></w:pPr>')
    return f"<w:p>{ppr}{run(text, italic=True, size=20)}</w:p>"


# --- images ---------------------------------------------------------------
_images = []


def image(path, width_in, cap):
    from PIL import Image
    with Image.open(path) as im:
        w, h = im.size
    cx = int(width_in * 914400)
    cy = int(cx * h / w)
    rid = f"rIdImg{len(_images)}"
    name = f"fig{len(_images)}_" + os.path.basename(path)
    _images.append((rid, name, path))
    n = 900 + len(_images)
    draw = (
        f'<w:drawing><wp:inline distT="0" distB="0" distL="0" distR="0">'
        f'<wp:extent cx="{cx}" cy="{cy}"/><wp:effectExtent l="0" t="0" r="0" b="0"/>'
        f'<wp:docPr id="{n}" name="Picture {n}"/>'
        f'<wp:cNvGraphicFramePr><a:graphicFrameLocks '
        f'xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" '
        f'noChangeAspect="1"/></wp:cNvGraphicFramePr>'
        f'<a:graphic xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main">'
        f'<a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture">'
        f'<pic:pic xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture">'
        f'<pic:nvPicPr><pic:cNvPr id="{n}" name="{name}"/><pic:cNvPicPr/></pic:nvPicPr>'
        f'<pic:blipFill><a:blip r:embed="{rid}"/><a:stretch><a:fillRect/></a:stretch>'
        f'</pic:blipFill><pic:spPr><a:xfrm><a:off x="0" y="0"/>'
        f'<a:ext cx="{cx}" cy="{cy}"/></a:xfrm>'
        f'<a:prstGeom prst="rect"><a:avLst/></a:prstGeom></pic:spPr></pic:pic>'
        f'</a:graphicData></a:graphic></wp:inline></w:drawing>')
    body = ('<w:p><w:pPr><w:keepNext/><w:spacing w:before="160" w:after="0"/>'
            f'<w:jc w:val="center"/></w:pPr><w:r>{draw}</w:r></w:p>')
    return body + caption(cap)


# --- tables ---------------------------------------------------------------
def table(rows, widths, cap=None, head=True, size=19):
    total = sum(widths)
    grid = "".join(f'<w:gridCol w:w="{w}"/>' for w in widths)
    body = ""
    for ri, rowdata in enumerate(rows):
        cells = ""
        for ci, cell in enumerate(rowdata):
            shade = ('<w:shd w:val="clear" w:color="auto" w:fill="EDF1F6"/>'
                     if (head and ri == 0) else "")
            tcpr = (f'<w:tcPr><w:tcW w:w="{widths[ci]}" w:type="dxa"/>{shade}'
                    f'<w:vAlign w:val="center"/></w:tcPr>')
            lines = str(cell).split("\n")
            paras = "".join(
                '<w:p><w:pPr><w:spacing w:before="40" w:after="40" w:line="240" '
                'w:lineRule="auto"/><w:jc w:val="left"/></w:pPr>'
                + run(ln, bold=(head and ri == 0), size=size) + "</w:p>"
                for ln in lines)
            cells += f"<w:tc>{tcpr}{paras}</w:tc>"
        trpr = '<w:trPr><w:tblHeader/></w:trPr>' if (head and ri == 0) else ""
        body += f"<w:tr>{trpr}{cells}</w:tr>"

    borders = ('<w:tblBorders>' + "".join(
        f'<w:{s} w:val="single" w:sz="4" w:space="0" w:color="AEB6C2"/>'
        for s in ("top", "left", "bottom", "right", "insideH", "insideV"))
        + "</w:tblBorders>")
    tbl = (f'<w:tbl><w:tblPr><w:tblW w:w="{total}" w:type="dxa"/>'
           f'<w:jc w:val="center"/>{borders}'
           f'<w:tblCellMar><w:left w:w="90" w:type="dxa"/>'
           f'<w:right w:w="90" w:type="dxa"/></w:tblCellMar></w:tblPr>'
           f'<w:tblGrid>{grid}</w:tblGrid>{body}</w:tbl>')
    out = tbl + '<w:p><w:pPr><w:spacing w:after="0"/></w:pPr></w:p>'
    if cap:
        out += caption(cap)
    return out
