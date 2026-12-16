"""The DC20 rulebook as a stream of what a reader sees, in reading order: headings (with their level), paragraphs, bullets and tables.

The book is laid out in two columns. Headings are set in Griffon (small caps: the first letter of a word is bigger than the rest, so a line's
level is read from its biggest letters), the body in Kings Caslon, the boxes ("Example:", "DC Tip:") in Quire and Freight Sans, and the tables
in Freight Sans at other sizes. Justified lines come as one span per word, and some bold words are printed twice: both are undone here.
"""
from __future__ import annotations

import re
from dataclasses import dataclass, field

import pymupdf

FOOTER_Y = 745          # the running footer ("THE DUNGEON COACH", the page number)
MID_X = 300             # left of it: the left column
BULLET = re.compile(r"^[•●▪‣⁃·�]\s*")


@dataclass
class Item:
    kind: str                     # head | text | bullet | box | table
    page: int
    text: str = ""
    level: int = 0                # head: 0 a part of the book, 1 a section, 2, 3 an entry, 4 and 5 parts of an entry
    rows: list[list[str]] = field(default_factory=list)      # table: the first row is its header when `header`
    header: bool = False
    col: int = 0
    y: float = 0.0
    lead: str = ""                # text: the bold words it starts with ("Range:"), if any


def is_table_span(font: str, size: float) -> bool:
    return (font.startswith("FreightSans") and abs(size - 9.0) > 0.2) or font.startswith("Lato")


def is_head_span(font: str) -> bool:
    return font.startswith("Griffon") or font.startswith("Arboria-Bold")


def level_of(spans: list[dict]) -> int:
    size = max(s["size"] for s in spans)
    if any(s["font"].startswith("Arboria") for s in spans):
        return 5                  # the title of a box ("Medicine (Action)")
    if size >= 29:
        return 0
    if size >= 20:
        return 1
    if size >= 15.5:
        return 2
    if size >= 13.5:
        return 3
    if size >= 11:
        return 4
    return 5


def clean(text: str) -> str:
    text = text.replace("­", "").replace("\t", " ")
    text = re.sub(r"\s+", " ", text)
    return text.strip()


def page_items(doc: pymupdf.Document, pno: int) -> list[Item]:
    page = doc[pno - 1]
    seen = set()
    body: dict[tuple, list[dict]] = {}
    table: list[dict] = []
    for b in page.get_text("dict")["blocks"]:
        for line in b.get("lines", []):
            for s in line["spans"]:
                if not s["text"].strip():
                    continue
                x0, y0, x1, y1 = s["bbox"]
                if y0 > FOOTER_Y:
                    continue
                key = (s["text"], round(x0), round(y0))
                if key in seen:
                    continue                      # printed twice (bold)
                seen.add(key)
                s = dict(s, x=x0, y=y0, x1=x1, base=s["origin"][1])
                if is_table_span(s["font"], s["size"]):
                    table.append(s)
                    continue
                col = 0 if x0 < MID_X else 1
                body.setdefault((col, round(s["base"] / 2.5)), []).append(s)

    items: list[Item] = []
    for (col, _), spans in sorted(body.items(), key=lambda kv: (kv[0][0], min(s["y"] for s in kv[1]))):
        spans.sort(key=lambda s: s["x"])
        text = ""
        last = None
        for s in spans:
            if last is not None and s["x"] - last["x1"] > 1.0 and not text.endswith(" ") and not s["text"].startswith(" "):
                text += " "
            text += s["text"]
            last = s
        x, y = spans[0]["x"], min(s["y"] for s in spans)
        if all(is_head_span(s["font"]) for s in spans):
            items.append(Item("head", pno, clean(text), level_of(spans), col=col, y=y))
            continue
        box = all(s["font"].startswith(("Quire", "FreightSans", "Perpetua", "Arboria")) for s in spans)
        lead = ""
        bold = [s for s in spans if "Bold" in s["font"]]
        if bold and spans[0] in bold:
            lead_text = ""
            for s in spans:
                if "Bold" not in s["font"]:
                    break
                lead_text += s["text"]
            if ":" in lead_text:
                lead = clean(lead_text.split(":")[0]) + ":"
        t = clean(text)
        if BULLET.match(t):
            items.append(Item("bullet", pno, clean(BULLET.sub("", t)), col=col, y=y, lead=lead))
        else:
            items.append(Item("box" if box else "text", pno, t, col=col, y=y, lead=lead))
        items[-1].x = x                                  # (where the line starts: a wrapped line of a bullet is indented)

    items.extend(tables_of(table, pno))
    items.sort(key=lambda it: (it.col, it.y))
    return items


def tables_of(spans: list[dict], pno: int) -> list[Item]:
    """The table spans of a page as tables: rows by their baseline, cells by their x; a table ends where a gap of more than 3 rows opens."""
    if not spans:
        return []
    rows: dict[int, list[dict]] = {}
    for s in spans:
        rows.setdefault(round(s["base"] / 3), []).append(s)
    ordered = sorted(rows.values(), key=lambda r: min(s["y"] for s in r))
    groups: list[list[list[dict]]] = []
    for r in ordered:
        y = min(s["y"] for s in r)
        if groups and y - max(s["y"] for s in groups[-1][-1]) < 40:
            groups[-1].append(r)
        else:
            groups.append([r])
    out = []
    for g in groups:
        starts = sorted({round(s["x"]) for r in g for s in r})
        cols: list[int] = []
        for x in starts:                      # the columns: the left edges the rows share
            if not cols or x - cols[-1] > 12:
                cols.append(x)
        table_rows = []
        header = False
        for r in g:
            cells = [""] * len(cols)
            r.sort(key=lambda s: s["x"])
            for s in r:
                i = max(j for j, cx in enumerate(cols) if cx <= round(s["x"]) + 12)
                cells[i] = clean(cells[i] + " " + s["text"])
            if not table_rows and all("Bold" in s["font"] or s["size"] >= 9.4 for s in r):
                header = True
            table_rows.append(cells)
        x0 = min(s["x"] for r in g for s in r)
        out.append(Item("table", pno, rows=table_rows, header=header, col=0 if x0 < MID_X else 1, y=min(s["y"] for s in g[0])))
    return out


def merge(items: list[Item]) -> list[Item]:
    """Lines into what they are part of: a heading over two lines, a paragraph over many, a bullet with its wrapped lines."""
    out: list[Item] = []
    for it in items:
        prev = out[-1] if out else None
        if prev and it.kind == "head" and prev.kind == "head" and prev.level == it.level and prev.page == it.page and it.y - prev.y < 34 and prev.col == it.col:
            prev.text = clean(prev.text + " " + it.text)
            continue
        same_flow = prev and prev.page == it.page and prev.col == it.col and 0 < it.y - prev.y < 15
        if prev and it.kind in ("text", "box") and same_flow and not it.lead and prev.kind in ("text", "bullet", "box") and (prev.kind == "box") == (it.kind == "box"):
            prev.text = join(prev.text, it.text)
            prev.y = it.y
            continue
        out.append(it)
    return out


def join(a: str, b: str) -> str:
    if a.endswith("-") and not a.endswith(" -") and b[:1].islower():
        return a[:-1] + b
    return a + " " + b


def stream(path: str, first: int, last: int) -> list[Item]:
    doc = pymupdf.open(path)
    items: list[Item] = []
    for p in range(first, last + 1):
        items.extend(page_items(doc, p))
    return merge(items)
