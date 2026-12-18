"""Builds DC20's data from the rulebook PDF (References/dc20/en/): the system folder (system.yaml, rules.yaml) and its Core pack (the cards).

    python tools/dc20/build.py [pdf]

What the book teaches is the rules: seven chapters (Core Rules, Combat Rules, General Rules, the Game Master Guide, Character Creation, and
the text of Ancestries and Classes), each a page of the Rules tab whose tabs are the book's sections. What a player picks from a list is a
card: spells, maneuvers, conditions, talents, ancestries, classes, skills, trades, weapons, armor, shields and spell focuses. Everything is
written in English, as the book says it; links to other parts of the book ("see “Prone” on page 132") become links of the Reference.
When the Monster Starter Pack is there too, its rules are an eighth chapter (starter.py); the monsters themselves are monsters.py's.
"""
from __future__ import annotations

import dataclasses
import json
import re
import sys
import warnings
from pathlib import Path

warnings.filterwarnings("ignore")
sys.path.insert(0, str(Path(__file__).resolve().parent))
from pdftree import Item, stream  # noqa: E402
import actions  # noqa: E402
import armor  # noqa: E402
import focuses  # noqa: E402
import weapons  # noqa: E402
import shields  # noqa: E402
import starter  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent.parent
PDF = ROOT / "References" / "dc20" / "en" / "DC20 RPG 0.10 Beta v1.0.pdf"
PDF_REL = "References/dc20/en/DC20 RPG 0.10 Beta v1.0.pdf"
STARTER = ROOT / starter.PDF_REL
SYSTEM = ROOT / "data" / "systems" / "dc20"
CORE = SYSTEM / "packs" / "core"
SOURCE = "rulebook"

CHAPTERS = [   # (id, title, first page, last page)
    ("coreRules", "Core Rules", 9, 39),
    ("combatRules", "Combat Rules", 40, 119),
    ("generalRules", "General Rules", 120, 148),
    ("gmGuide", "Game Master Guide", 149, 149),
    ("characterCreation", "Character Creation", 150, 161),
    ("ancestries", "Ancestries", 162, 166),
    ("classes", "Classes", 176, 177),
]


# ------------------------------------------------------------------------------------------------ text
def links(text: str) -> str:
    """“Prone” on page 132 -> [[Prone]]: a link of the Reference (to the rule, the card or the section with that name)."""
    text = re.sub(r"[“\"]([^”\"]{2,60})[”\"] (?:on|in) (?:page|pages) \d+(?:\s*(?:-|–|and)\s*\d+)?", lambda m: f"[[{m.group(1).strip()}]]", text)
    return text


def fix(text: str) -> str:
    return links(text.replace("�", "’").replace("’", "’").strip())


def table_of(it: Item) -> tuple[list[str], list[list[str]]]:
    """A table's header (with the rows that go on with it: "Health" over "Points") and its rows (a cell the book breaks over two lines
    is one cell: a row with nothing in its first cell goes on with the row above)."""
    rows = [list(r) for r in it.rows]
    header: list[str] = []
    if it.header and rows:
        header = rows.pop(0)
        while rows and not any(re.search(r"\d", c) for c in rows[0]) and sum(1 for c in rows[0] if c) >= 2:
            header = [f"{h} {c}".strip() for h, c in zip(header, rows.pop(0))]
    out: list[list[str]] = []
    for r in rows:
        if out and not r[0] and any(r) and any(out[-1][1:]):
            out[-1] = [f"{a} {b}".strip() if b else a for a, b in zip(out[-1], r)]
        else:
            out.append(r)
    return header, out


def table_yaml(name: str, it: Item) -> dict:
    header, rows = table_of(it)
    out = {"name": name, "columns": header, "rows": [{"cells": r} for r in rows]}
    if not header:
        out.pop("columns")
    return out


class Text:
    """A run of items as the text of a rule or a card: paragraphs, bullets ("• "), the boxes as they are; tables as markers, kept aside."""

    def __init__(self, owner: str):
        self.owner = owner
        self.lines: list[str] = []
        self.tables: list[dict] = []
        self.last_head = ""

    def add(self, it: Item) -> None:
        if it.kind == "table":
            name = self.last_head or self.owner
            n = sum(1 for t in self.tables if t["name"].startswith(name))
            name = name if n == 0 else f"{name} ({n + 1})"
            self.tables.append(table_yaml(name, it))
            self.lines.append(f"{{{{table: {name}}}}}")
        elif it.kind == "bullet":
            self.lines.append("• " + fix(it.text))
        elif it.kind == "head":
            self.lines.append(fix(it.text))
            self.last_head = fix(it.text)
            return
        else:
            self.lines.append(fix(it.text))
        self.last_head = ""

    def body(self) -> str:
        return "\n".join(l for l in self.lines if l and not re.fullmatch(r"CHAPTER \d+", l))


# ------------------------------------------------------------------------------------------------ rules
# The tabs of each chapter: the book's own groups of its sections (its index lists them all at one level). A section not named here is a
# tab of its own.
TABS = {
    "coreRules": [("Attributes", ["Attributes & Prime Modifier", "Attributes", "Prime Modifier"]),
                  ("Skills, Trades & Languages", ["Skills", "Trades", "Languages"]),
                  ("Mastery & Training", ["Mastery & Training", "Mastery Types", "Skill Mastery", "Trade Mastery", "Language Mastery",
                                          "Combat Mastery", "Combat Training"]),
                  ("Checks & Saves", ["Checks & Saves", "Checks", "Saves", "Dynamic Attack Saves", "Check vs Defense, Save, or DC",
                                      "Managing Multiples", "Advantage & Disadvantage", "Multiple Check Penalty", "Check & Save Outcomes"]),
                  ("Attacks & Defenses", ["Attacks & Defenses", "Attacks", "Defenses", "Health Points & Death’s Door", "Damage"])],
    "combatRules": [("Combat Resources", ["Combat Resources", "Mana Points", "Stamina Points", "Grit Points"]),
                    ("Actions", ["Actions", "Types of Actions", "Advanced Actions", "Reactions"]),
                    ("Maneuvers", ["Martial Chapter", "Maneuvers", "Categorizing Maneuvers", "Advanced Maneuvers"]),
                    ("Spellcasting", ["Spellcaster Chapter", "Categorizing Spells", "Advanced Spellcasting", "Spells"]),
                    ("Starting Combat", ["Starting Combat", "Initiative"])],
    "generalRules": [("Equipment", ["Weapons", "Customized Weapons", "Spell Focuses", "Customized Focuses", "Armor", "Customized Armor",
                                    "Shields", "Customized Shields", "Adventuring Supplies"]),
                     ("DCs in DC20", ["Difficulty Class (DC)"])],
    "characterCreation": [("Creating a Character", ["Player Character Creation"]),
                          ("Progression", ["Further Player Character Progression"]),
                          ("Talents", ["Talents", "General Talents", "Class Talents", "Multiclass Talents"]),
                          ("Character Paths", ["Character Paths", "Paragon Subclass"])],
}

# Sections that go on in the tab they are in (the Martial and the Spellcaster chapters both have an "Enhancements")
STAY = {"Enhancements"}

# Headings the book breaks over two lines with something between them: the first part's whole name, and where the second part is
RENAME = {"Further Player Character": "Further Player Character Progression"}
DROP = {(154, "Progression")}


def headings(items: list[Item]) -> list[Item]:
    """The headings put back together where the book breaks one over two lines ("Stacking Damage Vulnerabilities," / "Resistances, &
    Immunities"); the big titles of the book's parts (level 0) are left out: the chapters and tabs say them."""
    out: list[Item] = []
    for it in items:
        if it.kind == "head" and (it.level == 0 or (it.page, it.text.strip()) in DROP):
            continue
        if it.kind == "head":
            it = dataclasses.replace(it, text=RENAME.get(it.text.strip(), it.text))
        prev = next((o for o in reversed(out) if o.kind == "head"), None)
        if it.kind == "head" and prev is not None and prev.level == it.level and prev.page == it.page and (
                out[-1] is prev and (re.search(r"[,&(]$", prev.text.strip()) or prev.text.count("(") > prev.text.count(")"))):
            out[-1] = dataclasses.replace(prev, text=f"{prev.text.strip()} {it.text.strip()}")
            continue
        out.append(it)
    return out


ALIASES: dict[str, str] = {}   # a heading that is not a rule (a section, a group) -> the rule it is in


def relink(data, targets: set[str]):
    """Every [[link]] of the texts goes somewhere: to a rule or a card of that name, else to the rule its section or group is in
    ([[Grapple|Offensive Actions]]), else it is plain text."""
    low = {t.lower() for t in targets}
    alias = {k.lower(): v for k, v in ALIASES.items()}
    for t in targets:                                    # a condition that stacks is "Hindered X": [[Hindered]] is that one
        if t.endswith(" X"):
            alias.setdefault(t[:-2].lower(), t)

    def one(m):
        name = m.group(1)
        if name.lower() in low:
            return m.group(0)
        if name.lower() in alias:
            return f"[[{name}|{alias[name.lower()]}]]"
        return name

    if isinstance(data, dict):
        return {k: relink(v, targets) for k, v in data.items()}
    if isinstance(data, list):
        return [relink(v, targets) for v in data]
    if isinstance(data, str):
        return re.sub(r"\[\[([^\]|]+)\]\]", one, data)
    return data


def chapter(cid: str, title: str, items: list[Item], skip) -> dict:
    """A chapter of the Rules: its intro, then a rule for each of the book's sections (the headings of level 1 and 2), in the tab of its
    group (TABS); the smaller headings are the rule's own sections, in the book's order. `skip(i)`: the items that are cards, not rules."""
    root = {"id": f"rule_{cid}", "name": title, "nav": "Reference", "layout": "groups", "source": SOURCE, "page": items[0].page if items else 0}
    group_of = {h: t for t, hs in TABS.get(cid, []) for h in hs}
    intro = Text(title)
    rules: list[dict] = []
    tab = title
    current: dict | None = None
    text: Text | None = None
    sections: list[tuple[str, Text]] = []
    waiting: list[str] = []                      # headings with no text of their own: a link to one opens the rule after it

    def close():
        nonlocal current, text, sections
        if current is None:
            return
        body = text.body() if text else ""
        while sections and not sections[-1][1].body():                 # a heading with nothing under it, at the end
            sections.pop()
        secs = [{"name": n, "body": t.body()} for n, t in sections]   # (an empty one heads the ones after it: "Check Categories")
        tables = (text.tables if text else []) + [tb for _, t in sections for tb in t.tables]
        if body or secs or tables:
            if body:
                current["body"] = body
            if secs:
                current["sections"] = secs
            if tables:
                current["tables"] = tables
            rules.append(current)
            for w in waiting:
                ALIASES.setdefault(w, current["name"])
            waiting.clear()
            for n, _ in sections:
                ALIASES.setdefault(n, current["name"])
        else:
            waiting.append(current["name"])
        current, text, sections = None, None, []

    for i, it in enumerate(items):
        if skip(i):
            continue
        if it.kind == "head" and it.level <= 2:
            name = fix(it.text)
            close()
            if it.level == 1 and name not in STAY:
                tab = group_of.get(name, name)
                waiting.append(tab)
            elif name in group_of:
                tab = group_of[name]
            current = {"name": name, "tab": tab, "page": it.page}
            text = Text(name)
            continue
        if current is None:
            intro.add(it)
            continue
        if it.kind == "head":
            sections.append((fix(it.text), Text(fix(it.text))))
            continue
        (sections[-1][1] if sections else text).add(it)
    close()
    if intro.body():
        root["body"] = intro.body()
    if intro.tables:
        root["tables"] = intro.tables
    root["children"] = rules
    return root


# ------------------------------------------------------------------------------------------------ cards
def entries(items: list[Item], level: int, first: int, last: int, stop_levels=None) -> list[tuple[Item, list[Item], list[str]]]:
    """The headings of `level` on pages first..last, each with what comes under it (until the next heading of that level or above) and the
    headings above it (its groups)."""
    out = []
    groups: dict[int, str] = {}
    cur = None
    for it in items:
        if it.kind == "head" and it.level < level:
            groups[it.level] = fix(it.text)
            for k in list(groups):
                if k > it.level:
                    del groups[k]
            cur = None
            continue
        if it.kind == "head" and it.level == level and first <= it.page <= last:
            cur = (it, [], [groups[k] for k in sorted(groups)])
            out.append(cur)
            continue
        if it.kind == "head" and it.level == level:
            cur = None
            continue
        if cur is not None:
            cur[1].append(it)
    return out


def card_text(name: str, body: list[Item], fields: list[str]) -> tuple[list[dict], str, list[dict]]:
    """The fields a card starts with ("Cost: 1 AP"), as {label, value}, and the rest as its description."""
    out_fields = []
    text = Text(name)
    split = re.compile(r"(?:^|\s)(" + "|".join(map(re.escape, fields)) + r"):\s*") if fields else None
    for it in body:
        if split and it.kind in ("text", "bullet") and not text.lines and split.match(it.text):
            parts = split.split(it.text)               # "", label, value, label, value... (lines the PDF merged into one)
            for label, value in zip(parts[1::2], parts[2::2]):
                out_fields.append({"label": label, "value": fix(value)})
            continue
        text.add(it)
    return out_fields, text.body(), text.tables


def spells(items):
    out = []
    for head, body, groups in entries(items, 3, 68, 114):             # (the first spell is on the page of its school's words)
        fields, desc, tables = card_text(head.text, body, ["Source", "Spell List", "School", "Tags", "Cost", "Range", "Duration"])
        for f in fields:
            if f["label"] == "Spell List":                             # (one spell names its source this way)
                f["label"] = "Source"
        if not any(f["label"] == "Source" for f in fields):
            continue
        for f in fields:
            if f["label"] == "School":
                f["value"] = re.sub(r"\s+Spell$", "", f["value"])
        school = next((f["value"] for f in fields if f["label"] == "School"), "")
        source = next((f["value"] for f in fields if f["label"] == "Source"), "")
        out.append({"name": fix(head.text), "subtitle": f"{school} · {source}", "fields": fields, "description": desc, "page": head.page,
                    "school": school, "sources": [s.strip() for s in source.split(",")]})
    return out


def maneuvers(items):
    out = []
    for head, body, groups in entries(items, 3, 52, 58):
        kind = next((g for g in reversed(groups) if g.endswith("Maneuvers") and g != "Maneuvers"), "")
        first = body[0].text if body and body[0].kind == "text" else ""
        rest = body[1:] if first else body
        fields, desc, _ = card_text(head.text, rest, ["Cost", "Range", "Requirement", "Trigger"])
        out.append({"name": fix(head.text), "subtitle": fix(kind.replace(" Maneuvers", "")) or "Maneuver", "fields": fields,
                    "description": "\n".join(x for x in (fix(first), desc) if x), "page": head.page, "type": kind.replace(" Maneuvers", "")})
    return out


def conditions(items):
    out = []
    for head, body, groups in entries(items, 3, 142, 145):
        if "Conditions List" not in groups:
            continue
        _, desc, _ = card_text(head.text, body, [])
        out.append({"name": fix(head.text), "description": desc, "page": head.page})
    return out


def talents(items):
    out = []
    for head, body, groups in entries(items, 3, 155, 160):
        group = groups[-1] if groups else ""
        top = next((g for g in groups if g.endswith("Talents")), "")
        kind = {"General Talents": "General", "Multiclass Talents": "Multiclass"}.get(top, f"{group} Talent" if top == "Class Talents" else "Talent")
        fields, desc, _ = card_text(head.text, body, ["Prerequisite", "Prerequisites", "Requirement"])
        desc = re.sub(r"^[A-Za-z ]*Talent\n", "", desc)          # "General Talent": what its subtitle says
        card = {"name": fix(head.text), "subtitle": kind, "fields": fields, "description": desc, "page": head.page}
        if top == "Class Talents":
            card["class"] = group
        out.append(card)
    return out


def ancestries(items):
    out = []
    for head, body, groups in entries(items, 2, 167, 175):
        if head.text in ("Beast Traits",):
            continue
        _, desc, _ = card_text(head.text, body, [])
        out.append({"name": fix(head.text), "description": desc, "page": head.page})
    beast = next((e for e in entries(items, 2, 174, 175) if e[0].text == "Beast Traits"), None)
    if beast:
        for a in out:
            if a["name"] == "Beastborn":
                _, desc, _ = card_text("Beast Traits", beast[1], [])
                a["description"] += "\nBeast Traits\n" + desc
    return out


def classes(items):
    """A class: everything from its name to the next one's (its table, equipment, path, features and subclasses). Its tables go to the
    tables of the pack, and its text places them."""
    out, tables = [], []
    for head, body, _ in entries(items, 0, 178, 224):
        name = fix(head.text)
        text = Text(name)
        for it in body:
            text.add(it)
        for t in text.tables:
            t["name"] = t["name"] if t["name"].startswith(name) else f"{name}: {t['name']}"
        desc = text.body()
        for old, new in zip([tb["name"] for tb in text.tables], [t["name"] for t in text.tables]):
            desc = desc.replace(f"{{{{table: {old}}}}}", f"{{{{table: {new}}}}}")
        intro = next((fix(it.text) for it in body if it.kind == "text"), "")
        out.append({"name": name, "subtitle": intro.split(". ")[0][:120], "description": desc, "page": head.page})
        tables.extend(dict(t, source=SOURCE, page=head.page) for t in text.tables)
    return out, tables


def camel(*words: str) -> str:
    """An id from words: "Barbarian", "Rage" -> barbarianRage (a key: core/feature/barbarian-rage)."""
    parts = [w for w in re.split(r"[^A-Za-z0-9]+", " ".join(words)) if w]
    return (parts[0].lower() + "".join(w[:1].upper() + w[1:].lower() for w in parts[1:])) if parts else ""


def number(cell: str) -> int:
    m = re.search(r"[+-]?\d+", cell or "")
    return int(m.group(0)) if m else 0


def class_features(items, class_cards, class_tables):
    """What a sheet needs of a class, from its text and its table: its numbers at level 1 (HP, SP, MP, maneuvers and spells known), its
    Combat Training, whether it is martial, a spellcaster or both; and each of its features as a card of its own (`features`): the class,
    the level, the subclass, whether it is only flavor."""
    features = []
    by_name = {c["name"]: c for c in class_cards}
    for head, body, _ in entries(items, 0, 178, 224):
        cls = by_name.get(fix(head.text))
        if cls is None:
            continue
        table = next((t for t in class_tables if t["name"] == f"{cls['name']} Class Table"), None)
        if table:
            cols = [c.lower() for c in table.get("columns", [])]
            first = table["rows"][0]["cells"] if table["rows"] else []
            for col, key in (("health points", "hp"), ("stamina points", "sp"), ("mana points", "mp"), ("maneuvers known", "maneuvers_known"),
                             ("spells known", "spells_known"), ("cantrips known", "cantrips_known")):
                if col in cols:
                    cls[key] = number(first[cols.index(col)])
            cls["kind"] = "hybrid" if "stamina points" in cols and "mana points" in cols else ("spellcaster" if "mana points" in cols else "martial")
            cls["table"] = table["name"]
            # "Martials get +1 bonus Max HP every Level and Spellcasters don't get any bonus HP. Rogues and Spellblades get +1 bonus Max
            # HP every other Level" (Step 9): the bonus HP of each level, as "every", "odd" (levels 1, 3, 5...) or none
            if cls["name"] in ("Rogue", "Spellblade"):
                cls["hp_bonus"] = "odd"
            elif cls["kind"] == "martial":
                cls["hp_bonus"] = "every"
        level, subclass, section, cur = 0, "", "", None
        for it in body:
            if it.kind == "head" and it.level <= 2:
                t = fix(it.text)
                cur = None
                if it.level == 1:
                    section = "subclasses" if t == "Subclasses" else "features"
                    subclass = ""
                    continue
                m = re.match(r"Level (\d+) Class Features", t)
                if m:
                    level = int(m.group(1))
                elif section == "subclasses":
                    subclass, level = t, 3
                else:
                    level = 0                                 # Starting Equipment, the Path: text of the class, not features
                continue
            if it.kind == "head" and it.level == 3 and level:
                name = fix(it.text)
                flavor = name.endswith("(Flavor Feature)")
                name = name.replace(" (Flavor Feature)", "")
                cur = {"id": camel(cls["name"], subclass, name), "name": name, "source": SOURCE, "page": it.page,
                       "subtitle": f"{cls['name']} · {subclass + ' · ' if subclass else ''}Level {level}" + (" · Flavor" if flavor else ""),
                       "class": cls["name"], "level": level, "text": Text(name)}
                if subclass:
                    cur["subclass"] = subclass
                if flavor:
                    cur["flavor"] = True
                features.append(cur)
                continue
            if cur is not None:
                cur["text"].add(it)
            elif level == 0 and it.kind in ("text", "bullet") and it.text.startswith("Combat Training:"):
                cls["combat_training"] = fix(it.text.split(":", 1)[1])
    for cls in class_cards:                             # its Spell List: what spells it may learn (`spell_list` choices)
        m = re.search(r"Spell List: ([^\n]*)", cls["description"])
        if not m:
            continue
        text = m.group(1)
        sources = re.findall(r"(Arcane|Divine|Primal) Spell Source", text)
        schools = [x for x in re.findall(r"the (\w+) Spell School", text) if x != "chosen"]
        tags = re.search(r"Spell Tags: ([^.]*)\.", text) or re.search(r"have the ([\w ,]+?) Spell Tags", text)
        if sources:
            cls["spell_sources"] = sources
        if schools:
            cls["spell_schools"] = schools
        if tags:
            cls["spell_tags"] = [t.strip() for t in re.split(r",|\bor\b", tags.group(1)) if t.strip()]
        if c := re.search(r"Choose (\d+) Spell Schools", text):
            cls["spell_choice"] = f"schools:{c.group(1)}"
        elif re.search(r"choose 1 Spell Source", text, re.I):
            cls["spell_choice"] = "source:1"
    used = set()
    for f in features:
        f["description"] = f.pop("text").body()
        while f["id"] in used:
            f["id"] += "X"
        used.add(f["id"])
    for cls in class_cards:                             # the class's text does not copy its features: it includes their cards
        cls["description"] = include_features(cls["name"], cls["description"], [f for f in features if f["class"] == cls["name"]])
    return features


def include_features(owner: str, text: str, features) -> str:
    """A class's text with each feature (its heading and its words) replaced by the line that includes the feature's card."""
    lines, at = text.split("\n"), 0
    for f in features:                                  # (in reading order, so a repeated name finds its own)
        headings = (f["name"], f["name"] + " (Flavor Feature)")
        body = f["description"].split("\n") if f["description"] else []
        same = lambda a, b: a == b or (a.startswith("{{table:") and b.startswith("{{table:"))
        for i in range(at, len(lines) - len(body)):
            if lines[i] in headings and all(map(same, lines[i + 1:i + 1 + len(body)], body)):
                f["description"] = "\n".join(lines[i + 1:i + 1 + len(body)])     # (its tables go by the names the class gave them)
                lines[i:i + 1 + len(body)] = [f"{{{{include: {f['id']}}}}}"]
                at = i + 1
                break
        else:
            sys.exit(f"{owner}: the text of the feature {f['name']!r} is not in the class's text")
    return "\n".join(lines)


# What the program can do by itself with a trait: the numbers it changes, and the choice it asks for
TRAIT_EFFECTS = [
    (r"Your HP maximum increases by (\d+)", lambda m: {"hp": int(m.group(1))}),
    (r"Your HP maximum decreases by (\d+)", lambda m: {"hp": -int(m.group(1))}),
    (r"^Your Speed increases by (\d+)", lambda m: {"speed": int(m.group(1))}),
    (r"^Your Speed decreases by (\d+)", lambda m: {"speed": -int(m.group(1))}),
    (r"Death.s Door Threshold value is expanded by (\d+)", lambda m: {"death_threshold": int(m.group(1))}),
    (r"^Choose an Attribute\. The chosen Attribute increases by (\d+)", lambda m: {"attribute": "choice", "attribute_change": int(m.group(1))}),
    (r"^Choose an Attribute\. You decrease the chosen Attribute by (\d+)", lambda m: {"attribute": "choice", "attribute_change": -int(m.group(1))}),
    (r"^You decrease your (Might|Agility|Charisma|Intelligence) by (\d+)", lambda m: {"attribute": m.group(1).lower(), "attribute_change": -int(m.group(2))}),
    (r"^Your (Might|Agility|Charisma|Intelligence) increases by (\d+)", lambda m: {"attribute": m.group(1).lower(), "attribute_change": int(m.group(2))}),
    (r"^Choose an? ([A-Za-z ]*?)Skill\. Your Mastery Cap and Mastery Level in the chosen Skill both increase by 1", lambda m: {"expertise": "skill"}),
    (r"^Choose an? ([A-Za-z ]*?)Trade\. Your Mastery Cap and Mastery Level in the chosen Trade both increase by 1", lambda m: {"expertise": "trade"}),
]


def traits(ancestry_cards):
    """Each trait of an ancestry ("(1) Tough: Your HP maximum increases by 1.") as a card: its ancestry, its cost in Ancestry Points,
    whether it is a default or an expanded one, and what it changes that a sheet can work out. The ancestry's text does not copy them: each
    is replaced by the line that includes its card."""
    out = []
    for a in ancestry_cards:
        kind, cur, kept = "Default", None, []
        for raw in a["description"].split("\n"):
            line = raw.removeprefix("• ").strip()
            section = {"Default Traits": "Default", "Expanded Traits": "Expanded", "Beast Traits": "Beast"}.get(line)
            # a heading of a group of traits ("Mobility"), or the words that introduce one: the ancestry's, not the trait's before it
            heading = line.startswith("The following ") or line.startswith("Below is ") or (len(line) <= 30 and not re.search(r"[.:!?)]$", line))
            m = re.match(r"^\((-?\d+)\)\s*([^:]{2,60}):\s*(.+)$", line)
            if not m:
                if section:
                    kind, cur = section, None
                elif heading:
                    cur = None
                if cur:
                    cur["description"] += "\n" + line              # a trait's text that goes on over more lines
                else:
                    kept.append(raw)
                continue
            cost, name, text = int(m.group(1)), m.group(2).strip(), m.group(3).strip()
            card = {"id": camel(a["name"], name), "name": name, "source": SOURCE, "page": a["page"],
                    "subtitle": f"{a['name']} · {kind} · {cost} point{'s' if abs(cost) != 1 else ''}",
                    "fields": [{"label": "Cost", "value": str(cost)}], "description": text,
                    "ancestry": a["name"], "cost": cost, "type": kind}
            for pat, eff in TRAIT_EFFECTS:
                em = re.search(pat, text)
                if em:
                    card.update(eff(em))
                    break
            while any(t["id"] == card["id"] for t in out):
                card["id"] += "X"
            out.append(card)
            cur = card
            kept.append(f"{{{{include: {card['id']}}}}}")
        a["description"] = "\n".join(kept)
    return out


def languages(items):
    """The languages of the book (page 19): a card each, with its group (Mortal, Exotic, Divine, Outer) and who speaks it."""
    out, group, cur = [], "", None
    for it in items:
        if it.page != 19:
            continue
        if it.kind == "head" and it.level == 2 and it.text.endswith("Languages"):
            group, cur = fix(it.text).replace(" Languages", ""), None
            continue
        if it.kind == "head" and it.level == 5 and group:
            cur = {"name": fix(it.text), "subtitle": f"{group} Language", "group": group, "page": it.page, "lines": []}
            out.append(cur)
            continue
        if cur is not None and it.kind == "text":
            if it.text.startswith("Typical Speakers:"):
                cur["fields"] = [{"label": "Typical Speakers", "value": fix(it.text.split(":", 1)[1])}]
            else:
                cur["lines"].append(fix(it.text))
    for c in out:
        c["description"] = "\n".join(c.pop("lines"))
    return out


def skills_and_trades(items):
    skills, trades = [], []
    for head, body, groups in entries(items, 3, 12, 18):
        group = groups[-1] if groups else ""
        _, desc, _ = card_text(head.text, body, [])
        if not desc:
            continue
        if "Skills" in groups and group in ("Might", "Agility", "Intelligence", "Charisma", "Prime"):
            skills.append({"name": fix(head.text), "subtitle": f"{group} Skill", "attribute": group.lower(), "description": desc, "page": head.page})
        elif "Trades" in groups and group in ("Artistry", "Crafting", "Knowledge", "Services", "Subterfuge"):
            trades.append({"name": fix(head.text), "subtitle": f"{group} Trade", "category": group, "description": desc, "page": head.page})
    return skills, trades


def equipment(items):
    """Weapons, armor, shields and spell focuses: a card for each one the tables of the book list (a row may name several: "Sickle, Hand
    Axe, Throwing Star" are three with the same numbers)."""
    by_name = {}
    for it in items:
        if it.kind != "table":
            continue
        header, rows = table_of(it)
        h = [c.lower() for c in header]
        if not h:
            continue
        if h[:2] == ["styles", "type"]:
            kind = "weapon"
        elif h[0] == "type" and "properties" in h and len(h) == 2:
            kind = "focus"
        elif h[0] == "type" and "pdr" in " ".join(h):
            kind = "armor"
        elif h[0] == "type" and "pd" in h and "properties" in h:
            kind = "shield"
        else:
            continue
        group = []
        for r in rows:
            if r[0] and not any(r[1:]):             # a heading row: "Melee Weapons", then "One-Handed"; "Light Armor"
                group = [r[0]] if r[0].endswith("Weapons") or not group or not group[0].endswith("Weapons") else [group[0], r[0]]
                continue
            names = [n.strip() for n in (r[1] if kind == "weapon" else r[0]).split(",") if n.strip()]
            # (Armor's "Speed | Agility Checks" comes out as "Speed Agility" and a column with no name, its "Checks" a row below)
            split = {"armor": {"Speed Agility": "Speed", "": "Agility Checks"}, "shield": {"Agility": "Agility Checks"}}.get(kind, {})
            labels = [split.get(h, h) for h in header]
            fields = [{"label": labels[i], "value": r[i]} for i in range(len(header)) if r[i] and i != (1 if kind == "weapon" else 0)]
            if kind == "weapon":
                fields = [{"label": "Style", "value": r[0]}] + [f for f in fields if f["label"] != "Styles"]
            for n in names:
                if kind == "armor":
                    n = f"{n} ({group[-1]})" if group else n      # Defensive Light Armor and Defensive Heavy Armor
                card = {"name": n, "subtitle": " · ".join(group), "fields": fields, "page": it.page}
                by_name.setdefault(kind, []).append(card)
    return by_name


# ------------------------------------------------------------------------------------------------ files
def write(path: Path, data) -> None:
    """YAML written as JSON's way of quoting (every string double-quoted), which YAML reads the same: no surprise in a text."""
    path.parent.mkdir(parents=True, exist_ok=True)

    def emit(v, indent=0):
        pad = " " * indent
        if isinstance(v, dict):
            lines = []
            for k, x in v.items():
                if isinstance(x, (dict, list)) and x:
                    lines.append(f"{pad}{k}:")
                    lines.extend(emit(x, indent + 2))
                else:
                    lines.append(f"{pad}{k}: {scalar(x)}")
            return lines
        lines = []
        for x in v:
            if isinstance(x, dict) and x:
                sub = emit(x, indent + 2)
                sub[0] = f"{pad}- {sub[0].lstrip()}"
                lines.extend(sub)
            elif isinstance(x, list) and x:
                lines.append(f"{pad}-")
                lines.extend(emit(x, indent + 2))
            else:
                lines.append(f"{pad}- {scalar(x)}")
        return lines

    def scalar(x):
        if isinstance(x, bool):
            return "true" if x else "false"
        if isinstance(x, (int, float)):
            return str(x)
        if x == {} or x == []:
            return "{}" if isinstance(x, dict) else "[]"
        return json.dumps(str(x), ensure_ascii=False)

    path.write_text("\n".join(emit(data)) + "\n", encoding="utf-8", newline="\n")


CATEGORIES = [   # key, file, title, intro page of the Rules (optional)
    ("skill", "skills", "Skills"),
    ("trade", "trades", "Trades"),
    ("language", "languages", "Languages"),
    ("condition", "conditions", "Conditions"),
    ("maneuver", "maneuvers", "Maneuvers"),
    ("spell", "spells", "Spells"),
    ("talent", "talents", "Talents"),
    ("ancestry", "ancestries", "Ancestries"),
    ("trait", "traits", "Ancestry Traits"),
    ("class", "classes", "Classes"),
    ("feature", "features", "Class Features"),
    ("weapon", "weapons", "Weapons"),
    ("armor", "armor", "Armor"),
    ("shield", "shields", "Shields"),
    ("focus", "focuses", "Spell Focuses"),
    ("magicitem", "items", "Magic Items"),       # none in the rulebook: the GM makes them on the Rules tab
    ("creature", "monsters", "Monsters"),        # written by monsters.py, not from the rulebook
    ("table", "tables", "Tables"),
]


# The permanent bonuses the sheet adds up, on the cards that give them without a choice to make (systems/dc20/sheet.cpp reads these
# labels; "Unarmored ..." only counts while no armor is worn). A trait's extra HP and Speed are data of its own already.
FEATURE_BONUSES = {
    "Berserker": [("Unarmored AD", "+2"), ("Speed", "+1")],
    "Monk Training": [("Unarmored PD", "+2"), ("Speed", "+1"), ("Jump", "+1")],
    "Innate Power": [("Max MP", "+1")],
}
TRAIT_BONUSES = {
    "Quick Reactions": [("Unarmored PD", "+1")],
    "Thick-Skinned": [("Unarmored AD", "+1")],
    "Natural Armor": [("Unarmored PDR", "Yes")],
    "Hard Shell": [("Unarmored AD", "+1"), ("Speed", "-1")],
}


def condense(chapters: list[dict]) -> None:
    """What the book says in several places, or away from the cards it is about, put together: the pages of the Reference read as one."""
    by_id = {c["id"]: c for c in chapters}

    def take(source: str, pick, what: str) -> list[dict]:
        found = [r for r in by_id[source]["children"] if pick(r)]
        if not found:
            sys.exit(f"{by_id[source]['name']} has no rules of {what}")
        by_id[source]["children"] = [r for r in by_id[source]["children"] if r not in found]
        return [{k: v for k, v in r.items() if k != "tab"} for r in found]

    def page(title: str, rules: list[dict]) -> None:          # a chapter titled like a category is that page's "General Info"
        cid = f"rule_{title.lower()}"
        if cid not in by_id:
            by_id[cid] = {"id": cid, "name": title, "nav": "Reference", "source": SOURCE, "page": rules[0]["page"], "children": []}
            chapters.append(by_id[cid])
        by_id[cid]["children"] += rules

    page("Equipment", take("rule_generalRules", lambda r: r.get("tab") == "Equipment", "equipment"))
    page("Skills", take("rule_coreRules", lambda r: r.get("tab") == "Mastery & Training" and "Combat" not in r["name"], "mastery"))
    page("Talents", take("rule_characterCreation", lambda r: r.get("tab") == "Talents", "talents"))
    page("Classes", take("rule_characterCreation", lambda r: r.get("tab") == "Character Paths", "character paths"))

    # the book sets the Classes out in two columns, which read as one come out mixed: said again, shorter, each Class a link
    def links(*names: str) -> str:
        return ", ".join(f"[[{n}]]" for n in names)

    if "Spellcaster Classes" not in by_id["rule_classes"].get("body", ""):
        sys.exit("the Classes' introduction is not the one that was rewritten")
    by_id["rule_classes"]["body"] = "\n".join([
        "Every character belongs to a Class, which defines their role, strengths and progression.",
        "Martial Classes (physical prowess, tactics and Stamina): "
        + links("Barbarian", "Champion", "Commander", "Hunter", "Monk", "Rogue") + ".",
        "Spellcaster Classes (arcane, divine or primal magic): "
        + links("Bard", "Cleric", "Druid", "Sorcerer", "Warlock", "Wizard") + ".",
        "Both: the [[Spellblade]], which blends martial discipline with spellcasting.",
    ])

    # the rules about each kind of equipment go above its cards, said once (armor.py, shields.py, focuses.py, weapons.py)
    for said, title in ((armor, "Armor"), (focuses, "Spell Focuses"), (weapons, "Weapons"), (shields, "Shields")):
        taken = take("rule_equipment", lambda r: r["name"] in said.REPLACED, title)
        if sorted(r["name"] for r in taken) != sorted(said.REPLACED):
            sys.exit(f"the rules about {title} are not the ones that were rewritten")
        ALIASES.update({name: title for name in said.REPLACED if name != title})
    # what Maneuvers are is the header of their General Info, not a line of its list
    by_id["rule_maneuvers"]["body"] = take("rule_maneuvers", lambda r: r["name"] == "Maneuvers", "Maneuvers")[0]["body"]

    # the Game Master Guide is one rule: a tab of the Core Rules, not a chapter of its own
    guide = by_id.pop("rule_gmGuide")
    by_id["rule_coreRules"]["children"] += [{**r, "tab": guide["name"]} for r in guide["children"]]
    chapters.remove(guide)
    ALIASES[guide["name"]] = "Core Rules"

    # the Actions tab says much of itself twice: said once, as three tabs (actions.py); what led to one of the old rules leads to its tab
    combat = by_id["rule_combatRules"]["children"]
    at = [i for i, r in enumerate(combat) if r["name"] in actions.REPLACED]
    if [combat[i]["name"] for i in at] != actions.REPLACED:
        sys.exit("the Actions tab is not the one that was rewritten")
    combat[at[0]:at[-1] + 1] = actions.RULES
    now = {name: "How Reactions Work" if "React" in name else "Minor Actions" if name == "Taking an Action" else "Combat Rules" for name in actions.REPLACED}
    ALIASES.update({k: now.get(v, v) for k, v in ALIASES.items()})
    ALIASES.update({old: new for old, new in now.items() if old != new})
    ALIASES.update({"Minor Action": "Minor Actions", "Sustained Action": "Sustain", "Moving the Target": "Grapple", "Ending a Grapple": "Grapple"})

    # the Wild Magic Table is with the spells; the lists of spells by source repeat what every spell card says
    take("rule_combatRules", lambda r: r["name"] == "Wild Magic Table", "the Wild Magic Table")
    take("rule_spells", lambda r: r["name"] == "Spells sorted by Sources", "the lists of spells")

    # a page for each School of Magic repeats its section of "Schools of Magic"
    spells_rules = {r["name"]: r for r in by_id["rule_spells"]["children"]}
    schools = {s["name"]: s["body"] for s in spells_rules["Schools of Magic"]["sections"]}
    for name, body in schools.items():
        own = spells_rules.get(name)
        if own is None or own.get("sections") or own.get("tables") or not body.startswith(own.get("body", "").strip()):
            sys.exit(f"the page of the school {name} says more than its section")
    take("rule_spells", lambda r: r["name"] in schools, "the schools")

    # and a page for each type of Maneuver, its section of "Maneuver Types"
    kinds = {r["name"]: r for r in by_id["rule_maneuvers"]["children"]}["Maneuver Types"]["sections"]
    for section in kinds:
        own = take("rule_maneuvers", lambda r: r["name"] == f"{section['name']} Maneuvers", section["name"])[0]
        said, more = section["body"].strip(), own["body"].strip()
        if not more.startswith(said):
            sys.exit(f"the page of {own['name']} says something else than its section")
        section["body"] = more


def main(pdf: str) -> int:
    items = stream(pdf, 9, 224)
    print(f"read {len(items)} pieces of text")

    spell_cards = spells(items)
    maneuver_cards = maneuvers(items)
    condition_cards = conditions(items)
    talent_cards = talents(items)
    ancestry_cards = ancestries(items)
    class_cards, class_tables = classes(items)
    feature_cards = class_features(items, class_cards, class_tables)
    trait_cards = traits(ancestry_cards)
    language_cards = languages(items)
    skill_cards, trade_cards = skills_and_trades(items)
    gear = equipment(items)

    # the rules: what is not a card (the entries of the card pages are skipped; their group's text stays)
    card_heads = {(e["page"], e["name"]) for cards in (spell_cards, maneuver_cards, condition_cards, talent_cards) for e in cards}
    chapters = []
    for cid, title, first, last in CHAPTERS:
        part = headings([it for it in items if first <= it.page <= last])
        skipping = [False] * len(part)
        inside = False
        for i, it in enumerate(part):
            if it.kind == "head" and it.level <= 3:
                inside = (it.page, fix(it.text)) in card_heads
            skipping[i] = inside
        chapters.append(chapter(cid, title, part, lambda i, s=skipping: s[i]))
    if STARTER.is_file():                         # the Monster Starter Pack: its guide is the chapter "Monsters"
        chapters.append(starter.chapter(str(STARTER)))
    else:
        print(f"  (no {starter.PDF_REL}: no Monsters chapter)")

    # the rules about Conditions, Maneuvers and Spellcasting live with their cards: a chapter of their own, titled like the category, is its page's
    # "General Info"
    for source_id, about_what, category in (("rule_generalRules", "Conditions", "Conditions"), ("rule_combatRules", "Maneuvers", "Maneuvers"),
                                            ("rule_combatRules", "Spellcasting", "Spells")):
        source = next(c for c in chapters if c["id"] == source_id)
        about = [r for r in source["children"] if r.get("tab") == about_what]
        if not about:
            sys.exit(f"{source['name']} has no rules about {about_what}")
        source["children"] = [r for r in source["children"] if r not in about]
        chapters.append({"id": f"rule_{category.lower()}", "name": category, "nav": "Reference", "source": SOURCE, "page": about[0]["page"],
                         "children": [{k: v for k, v in r.items() if k != "tab"} for r in about]})
    # skills, trades and languages are cards: of their tab of Core Rules only the general rules stay, as their page's "General Info"
    # (a chapter titled like the Skills); what each one covers is on its card
    core = next(c for c in chapters if c["id"] == "rule_coreRules")
    tab = [r for r in core["children"] if r.get("tab") == "Skills, Trades & Languages"]
    core["children"] = [r for r in core["children"] if r not in tab]
    named = {r["name"]: {k: v for k, v in r.items() if k != "tab"} for r in tab}
    if not {"Skills", "Trades", "Languages", "Knowledge"} <= named.keys():
        sys.exit("Core Rules has not the rules of Skills, Trades and Languages")
    named["Trades"].setdefault("sections", []).append({"name": "Custom Knowledge Trades", "body": named["Knowledge"]["body"]})
    chapters.append({"id": "rule_skills", "name": "Skills", "nav": "Reference", "source": SOURCE, "page": named["Skills"]["page"],
                     "children": [named[n] for n in ("Skills", "Trades", "Languages")]})
    condense(chapters)
    targets = {r["name"] for c in chapters for r in [c, *c["children"]]}
    cards = [spell_cards, maneuver_cards, condition_cards, talent_cards, ancestry_cards, class_cards, skill_cards, trade_cards, feature_cards,
             trait_cards, language_cards, *gear.values()]
    targets |= {c["name"] for cs in cards for c in cs} | {t for t, _, _ in [(x[2], 0, 0) for x in CATEGORIES]}
    chapters = relink(chapters, targets)
    (spell_cards, maneuver_cards, condition_cards, talent_cards, ancestry_cards, class_cards, skill_cards, trade_cards, feature_cards,
     trait_cards, language_cards) = (relink(x, targets) for x in cards[:11])
    gear = {k: relink(v, targets) for k, v in gear.items()}

    SYSTEM.mkdir(parents=True, exist_ok=True)
    write(SYSTEM / "system.yaml", {
        "id": "dc20", "name": "DC20", "ruleset": "dc20",
        "categories": [{"key": k, "file": f, "title": t, "loader": "table" if k == "table" else "card"} for k, f, t in CATEGORIES],
        "reference": ["spells", "maneuvers", "conditions", "monsters", "talents", "ancestries", "traits", "classes", "features", "skills", "trades", "languages", "weapons", "armor", "shields", "focuses", "items"],
    })
    (SYSTEM / "system.yaml").write_text(
        "# DC20 (docs/SYSTEMS.md): made by tools/dc20/build.py from the rulebook (DC20 RPG 0.10 Beta). Its cards are generic cards (a name, its\n"
        "# fields and its text); its rules are seven chapters of the Rules tab, and the Monster Starter Pack's guide an eighth. Its monsters are\n"
        "# written by tools/dc20/monsters.py.\n" + (SYSTEM / "system.yaml").read_text(encoding="utf-8"),
        encoding="utf-8", newline="\n")
    write(SYSTEM / "rules.yaml", {"format": 1, "rules": chapters})

    write(CORE / "manifest.yaml", {
        "format": 1, "id": "core", "name": "DC20 Core", "system": "dc20", "version": "0.10", "author": "The Dungeon Coach",
        "description": "The DC20 RPG 0.10 Beta rulebook: its rules, spells, maneuvers, conditions, talents, ancestries, classes and equipment; and the Monster Starter Pack: its guide to building monsters and its example monsters.",
        "sources": [{"key": SOURCE, "title": "DC20 RPG 0.10 Beta", "short": "Rulebook", "file": PDF_REL, "pages": 231, "page_offset": 0},
                    {"key": starter.SOURCE, "title": starter.TITLE, "short": "Monsters", "file": starter.PDF_REL, "pages": 10, "page_offset": 0}],
    })
    def pack(file, key, cards, extra=(), intro=None):
        rows = []
        for c in cards:
            row = {"name": c["name"], "source": SOURCE}
            for k in ("subtitle", "fields", "description", "page", *extra):
                if c.get(k) not in (None, "", []):
                    row[k] = c[k]
            rows.append(row)
        write(CORE / f"{file}.yaml", {**({"intro": intro} if intro else {}), file: rows})
        print(f"  {file}: {len(rows)}")

    for cards, bonuses in ((feature_cards, FEATURE_BONUSES), (trait_cards, TRAIT_BONUSES)):
        for name, fields in bonuses.items():
            found = [c for c in cards if c["name"] == name]
            if not found:
                sys.exit(f"no card {name} to give its bonuses to")
            for c in found:
                c["fields"] = [*c.get("fields", []), *({"label": k, "value": v} for k, v in fields)]

    pack("items", "magicitem", [])
    pack("spells", "spell", spell_cards, ("school", "sources"))
    pack("maneuvers", "maneuver", maneuver_cards, ("type",))
    pack("conditions", "condition", condition_cards)
    pack("talents", "talent", talent_cards, ("class",))
    pack("ancestries", "ancestry", ancestry_cards)
    pack("classes", "class", class_cards, ("kind", "hp", "hp_bonus", "sp", "mp", "maneuvers_known", "spells_known", "cantrips_known", "combat_training", "table", "spell_sources", "spell_schools", "spell_tags", "spell_choice"))
    pack("features", "feature", feature_cards, ("id", "class", "subclass", "level", "flavor"))
    pack("traits", "trait", trait_cards, ("id", "ancestry", "cost", "type", "hp", "speed", "death_threshold", "attribute", "attribute_change", "expertise"))
    pack("skills", "skill", skill_cards, ("attribute",))
    pack("trades", "trade", trade_cards, ("category",))
    pack("languages", "language", language_cards, ("group",))
    pack("weapons", "weapon", gear.get("weapon", []), intro=weapons.intro())
    pack("armor", "armor", gear.get("armor", []), intro=armor.intro())
    pack("shields", "shield", gear.get("shield", []), intro=shields.intro())
    pack("focuses", "focus", gear.get("focus", []), intro=focuses.intro())
    write(CORE / "tables.yaml", {"tables": class_tables})
    print(f"  tables: {len(class_tables)}; rules: {sum(len(c['children']) for c in chapters)} in {len(chapters)} chapters")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else str(PDF)))
