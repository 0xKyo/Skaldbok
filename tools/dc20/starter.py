"""The DC20 Monster Starter Pack (References/dc20/en/DC20_Monster_Starter_Pack.pdf): its guide to building monsters, as a chapter of the
Rules ("Monsters"). build.py calls `chapter(pdf)`; its five example monsters are cards of the Core pack, written by monsters.py from
tools/dc20/monsters/starter.yaml.

The pack's PDF marks no headings by font and its tables come out of it in pieces, so the headings are named here (HEADS) and its three
tables are written out (TABLES), as the pack prints them.
"""
from __future__ import annotations

import re

from pdftree import Item, stream

SOURCE = "starter"
PDF_REL = "References/dc20/en/DC20_Monster_Starter_Pack.pdf"
TITLE = "DC20 Monster Starter Pack"

# (tab, rule, its sections): every heading of the guide, in its order. A paragraph that starts with one of them starts it.
HEADS = [
    ("Building Monsters", "Basics of Monster Building", []),
    ("Building Monsters", "Monster Statistics", ["Monster Speed", "Monster Checks & Saves"]),
    ("Building Monsters", "Monster Survivability", ["Determining Defense, Health, and Damage Reduction"]),
    ("Building Monsters", "Monster Damage", []),
    ("Building Monsters", "Monster Action Points", []),
    ("Features & Maneuvers", "Monster Features", ["Class Features", "Quick Features"]),
    ("Features & Maneuvers", "Monster Maneuvers", []),
    ("Features & Maneuvers", "Monster Passive Effects", []),
    ("Difficulty", "Monster Difficulties", []),
    ("Difficulty", "Monster Stat Examples", []),
    ("Difficulty", "Monster Stat Ranges", []),
    ("Encounters", "Encounter Planning", ["Encounter Health", "Encounter Action Points"]),
    ("Game Master Tips", "Monster Action Point Tips", ["Tally Marks", "Use Dice", "Glass Beads / Gems / Tokens", "Monster Combos",
                                                       "Alternative Monster Action Economy"]),
    ("Legendary Monsters", "Legendary Monsters", ["Legendary Action Points (LAP)", "Example Scenarios", "Boss Points",
                                                  "Boss Point Default Uses", "Boss Point Specific Creature Example Uses"]),
]
SKIP = {"Game Master Tips", "These are just tips on running Combat in DC20."}     # a heading with only a greeting under it


def _cells(*rows):
    return [{"cells": [str(c) for c in r]} for r in rows]


TABLES = {
    "PC Averages at Level 1": {
        "name": "PC Averages at Level 1",
        "columns": ["Statistic", "Average PC", "Physical PC", "Mental PC"],
        "rows": _cells(["Health", 9, 11, 5], ["Physical Defense", 10, 12, 8], ["Mystical Defense", 10, 6, 14],
                       ["Damage Reduction", 0, 1, 0], ["Attack & Spell Check", "+4", "+4", "+4"],
                       ["Damage per Round", "4 or 5", "4 or 5", "4 or 5"], ["Speed", 5, 5, 5], ["Action Points", 4, 4, 4]),
    },
    "Example Level 1 & 2 Monster Statistics": {
        "name": "Example Level 1 & 2 Monster Statistics",
        "columns": ["Statistic", "Minion", "Low", "Mid", "High", "Boss", "Solo"],
        "rows": _cells(["Health (Level 1)", 1, 5, 10, 15, 20, 25], ["Health (Level 2)", 2, 7, 15, 20, 25, 35],
                       ["Physical Defense", 10, 8, 12, 14, 16, 16], ["Mystical Defense", 8, 8, 8, 10, 12, 14],
                       ["Damage Reduction", 0, 0, 0, 0, 1, 1], ["Attack & Spell Check", "+4", "+4", "+4", "+4", "+4", "+4"],
                       ["Damage per Attack", 1, 1, 1, 2, 3, 3], ["Speed", 5, 5, 5, 5, 5, 7], ["Action Points", 2, 4, 4, 4, 4, 8],
                       ["Legendary Action Points", 0, 0, 0, 0, 2, 4]),
    },
    "Monster Stat Ranges": {
        "name": "Monster Stat Ranges",
        "columns": ["Statistic", "Low", "Middle", "High"],
        "rows": _cells(["Health", "2-5", "8-12", "25-35"], ["Physical Defense", 8, 12, 17], ["Mystical Defense", 6, 10, 16],
                       ["Damage Reduction", 0, 0, 1], ["Attack & Spell Check", "+2", "+4", "+5"], ["Base Damage", 1, 2, 3],
                       ["Speed", 3, 5, 7], ["Action Points", 2, 4, 4], ["Legendary Action Points", 0, 1, 3]),
    },
}
TABLE_AFTER = {"PC Averages at Level 1": "PC Averages at Level 1",                 # the text it comes after -> the table
               "Example Level 1 & 2 Monster Statistics": "Example Level 1 & 2 Monster Statistics",
               "Monster Stat Ranges": "Monster Stat Ranges"}


def fix(text: str) -> str:
    """The pack's font has no curly quotes: they come out as "�". Between letters it is an apostrophe; before a word an opening quote;
    after one a closing quote (two of them in the pack are an ellipsis)."""
    text = text.replace("Reactions� then", "Reactions… then").replace("cool� when", "cool… when")
    text = re.sub(r"(?<=\w)�(?=\w)", "’", text)
    text = re.sub(r"�(?=\w)", "“", text)
    text = text.replace("�", "”")
    return re.sub(r"\s+", " ", text).strip()


def heading(text: str, name: str) -> bool:
    """A paragraph that starts with a heading's name: not when the name goes on into a bold lead ("Monster Damage Reduction: ...")."""
    if text == name:
        return True
    if not text.startswith(name + " "):
        return False
    return not re.match(r"[\w&/()]+:", text[len(name) + 1:])


def chapter(pdf: str) -> dict:
    items = [it for it in stream(pdf, 3, 8)]
    heads = {r: (tab, r) for tab, r, _ in HEADS}
    sections = {s: r for _, r, ss in HEADS for s in ss}
    names = sorted([*heads, *sections, *TABLE_AFTER], key=len, reverse=True)

    intro: list[str] = []
    rules: list[dict] = []
    rule: dict | None = None
    lines: list[str] = []                        # the text being written: the rule's body or its last section's
    tables_done: set[str] = set()

    def flush():
        if rule is None:
            intro.extend(lines)
        elif rule.get("sections"):
            rule["sections"][-1]["body"] = "\n".join(lines)
        else:
            rule["body"] = "\n".join(lines)
        lines.clear()

    for it in items:
        text = fix(it.text)
        if it.kind == "table" or not text or text in SKIP or text.startswith("These are just tips on running Combat"):
            continue
        head = next((n for n in names if heading(text, n)), None) if it.kind == "text" else None
        if head:
            rest = text[len(head):].strip()
            if head in heads:
                flush()
                tab, name = heads[head]
                rule = {"name": name, "tab": tab, "source": SOURCE, "page": it.page}
                rules.append(rule)
            if head in TABLE_AFTER:                  # the table comes where its title is ("Monster Stat Ranges" is a rule's too)
                name = TABLE_AFTER[head]
                if head in heads and rest:
                    lines.append(rest)
                    rest = ""
                if name not in tables_done:
                    tables_done.add(name)
                    lines.append(f"{{{{table: {name}}}}}")
                    rule.setdefault("tables", []).append(TABLES[name])
                if rest:
                    lines.append(rest)
                continue
            if head in sections:
                flush()
                rule.setdefault("sections", []).append({"name": head, "body": ""})
            if rest:
                lines.append(rest)
            continue
        if it.kind == "bullet":
            if text.startswith("Damage Type:"):                    # the pack's fourth group of quick features has no heading in the text
                lines.append("Other Ideas")
            lines.append("• " + text)
        else:
            lines.append(text)
    flush()
    for r in rules:                               # a heading with nothing of its own under it, before its sections
        if not r.get("body"):
            r.pop("body", None)
    root = {"id": "rule_monsters", "name": "Monsters", "nav": "Reference", "layout": "groups", "source": SOURCE, "page": 3,
            "body": "\n".join(intro), "children": rules}
    return root
