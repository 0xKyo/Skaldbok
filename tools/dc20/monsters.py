"""DC20's monsters: checks them against the Monster Starter Pack's numbers and writes them as cards, with the art prompt of each.

    python tools/dc20/monsters.py            # check, then write the packs and the art files
    python tools/dc20/monsters.py --check    # only check (exit 1 on an error; --strict: on a warning too)
    python tools/dc20/monsters.py --table    # the target numbers by level and tier, as a Markdown table
    python tools/dc20/monsters.py --stats    # how many there are by level, tier, type and role

The monsters are written by hand in tools/dc20/monsters/*.yaml (the skill "crear-monstruo", .claude/skills/crear-monstruo, says how):
starter.yaml holds the Starter Pack's five, which go to the Core pack (data/systems/dc20/packs/core/monsters.yaml); every other file goes
to the Skaldbok Bestiary pack (data/systems/dc20/packs/bestiary/). Each monster becomes a card: its numbers and lists as the card's data
(what the sheet of a monster draws), its stat block as fields and text (what the Reference and the search show), its `art` prompt for
ComfyUI, and its `image` (images/monsters/<id>.png in its pack) once that picture is there. The prompts of all of them are also written
to data/systems/dc20/art/ (prompts.txt, one a line; prompts.csv, with the file each picture is saved as).

The Starter Pack gives the numbers of levels 1 and 2. Above them they are extrapolated as the player characters grow (TARGETS below):
their Attack Check (Combat Mastery + the Attribute Limit) sets the monsters' Attack, Save DC and Defenses (a 65% hit rate, as the pack
asks); Health grows 5 a level, as the pack's own Encounter HP formula does from level 1 to 2; base damage grows 1 every 2 levels, a third
of a character's Health a round.
"""
from __future__ import annotations

import argparse
import csv
import json
import math
import re
import sys
from collections import Counter
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = Path(__file__).resolve().parent / "monsters"
SYSTEM = ROOT / "data" / "systems" / "dc20"
PACKS = SYSTEM / "packs"
ART = SYSTEM / "art"

SIZES = ["Tiny", "Small", "Medium", "Large", "Huge", "Gargantuan"]
TYPES = ["Aberration", "Beast", "Celestial", "Construct", "Dragon", "Elemental", "Fey", "Fiend", "Giant", "Humanoid", "Monstrosity",
         "Ooze", "Plant", "Undead"]
TIERS = ["Minion", "Low", "Mid", "High", "Boss", "Solo"]
ROLES = ["Brute", "Skirmisher", "Lurker", "Leader", "Artillery", "Controller", "Defender", "Support"]
ATTRS = ["might", "agility", "charisma", "intelligence"]
SHORT = {"might": "MIG", "agility": "AGI", "charisma": "CHA", "intelligence": "INT"}
DAMAGE = ["Bludgeoning", "Piercing", "Slashing", "Cold", "Corrosion", "Fire", "Lightning", "Poison", "Psychic", "Radiant", "Umbral", "True"]
SKILLS = ["Athletics", "Intimidation", "Acrobatics", "Trickery", "Stealth", "Investigation", "Medicine", "Survival", "Animal", "Insight",
          "Influence", "Awareness"]
MAX_LEVEL = 10

# ComfyUI: the style of every picture (a painted storybook bestiary: watercolor and ink on paper, an earthy palette, the creature whole
# on white), and what to keep out of it
STYLE = ("storybook fantasy bestiary illustration, hand-painted watercolor and ink on textured paper, fine sepia ink linework, "
         "muted earthy palette of ochre, rust red, olive green and warm grey, soft washes, detailed and characterful, "
         "full body, plain white background with a soft painted vignette")
NEGATIVE = ("photo, photorealistic, 3d render, cgi, anime, manga, neon colors, oversaturated, glossy, text, letters, watermark, "
            "signature, logo, frame, border, cropped, blurry, lowres, jpeg artifacts, extra limbs, deformed anatomy")
SIZE_WORDS = {"Tiny": "tiny creature", "Small": "small creature", "Medium": "man-sized", "Large": "large creature, towering over a man",
              "Huge": "huge creature, dwarfing the trees", "Gargantuan": "colossal creature of immense scale"}


# ------------------------------------------------------------------------------------------------ the numbers
def combat_mastery(level: int) -> int:
    return math.ceil(level / 2)


def attribute_limit(level: int) -> int:
    return 3 + (level >= 5) + (level >= 10)


def pc_check(level: int) -> int:
    """A player character's Attack Check at a level: Combat Mastery + the Attribute Limit (+4 at levels 1 and 2)."""
    return combat_mastery(level) + attribute_limit(level)


def targets(level: int, tier: str) -> dict:
    """What a monster of this level and tier has, as the Starter Pack's tables say for levels 1 and 2 and grown from them above."""
    t = TIERS.index(tier)
    check = pc_check(level)
    mid = 5 * level + 5
    half = math.ceil(level / 2)
    hp = [min(level, 2 + level // 4), mid // 2, mid, mid + 5 * half, mid + 10 * half, (mid * 5 // 2) // 5 * 5][t]
    pd_mid, ad_mid = 8 + check, 6 + check
    return {
        "hp": hp,
        "pd": pd_mid + [-2, -4, 0, 2, 4, 4][t],
        "ad": ad_mid + [-2, -2, -2, 0, 2, 4][t],
        "pd_range": (pd_mid - 4, pd_mid + 5),               # the pack's Low and High (8 and 17 at level 1)
        "ad_range": (ad_mid - 4, ad_mid + 6),               # (6 and 16)
        "dr_max": 1 + (level - 1) // 4,
        "dr": [0, 0, 0, 0, 1, 1][t] * (1 + (level - 1) // 4),
        "attack": check,
        "save_dc": 10 + check,
        "damage": 1 + (level - 1) // 2 + [0, 0, 0, 1, 2, 2][t],
        "ap": [2, 4, 4, 4, 4, 8][t],
        "lap": [0, 0, 0, 0, 2, 4][t],
        "speed": 5,
        "cm": combat_mastery(level),
        "attr_max": attribute_limit(level) + (1 if t >= 4 else 0),
    }


def table_markdown() -> str:
    out = ["| Nivel | Ataque / CD | CM | Límite atr. | PD (rango) | AD (rango) | RD máx | Daño base (Mid) | PV Minion | Low | Mid | High | Boss | Solo |",
           "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for lv in range(1, MAX_LEVEL + 1):
        m = targets(lv, "Mid")
        hps = [targets(lv, t)["hp"] for t in TIERS]
        out.append(f"| {lv} | +{m['attack']} / {m['save_dc']} | {m['cm']} | {attribute_limit(lv)} | {m['pd']} ({m['pd_range'][0]}–{m['pd_range'][1]}) "
                   f"| {m['ad'] + 2} ({m['ad_range'][0]}–{m['ad_range'][1]}) | {m['dr_max']} | {m['damage']} | " + " | ".join(map(str, hps)) + " |")
    return "\n".join(out)


# ------------------------------------------------------------------------------------------------ reading and checking
def slug(name: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


def signed(n: int) -> str:
    return f"+{n}" if n >= 0 else f"−{-n}"


class Problems:
    def __init__(self):
        self.errors: list[str] = []
        self.warnings: list[str] = []

    def error(self, where: str, text: str):
        self.errors.append(f"{where}: {text}")

    def warn(self, where: str, text: str):
        self.warnings.append(f"{where}: {text}")


ACTION = re.compile(r"^\((\d+)\) [^:]+: .+")
ENHANCE = re.compile(r"^\(\+(\d+)\) [^:]+: .+")
DAMAGE_RE = re.compile(r"(\d+) (" + "|".join(DAMAGE) + r")\b")


def check(m: dict, where: str, p: Problems) -> None:
    for key in ("name", "size", "type", "level", "role", "tier", "hp", "pd", "ad", "attributes", "actions", "lore", "art"):
        if m.get(key) in (None, "", []):
            p.error(where, f"falta `{key}`")
    if p.errors and p.errors[-1].startswith(where):
        return
    if m["size"] not in SIZES:
        p.error(where, f"tamaño «{m['size']}» no es uno de {SIZES}")
    if m["type"] not in TYPES:
        p.error(where, f"tipo «{m['type']}» no es uno de {TYPES}")
    if m["tier"] not in TIERS:
        p.error(where, f"tier «{m['tier']}» no es uno de {TIERS}")
        return
    if m["role"] not in ROLES:
        p.error(where, f"rol «{m['role']}» no es uno de {ROLES}")
    lv = m["level"]
    if not isinstance(lv, int) or not 1 <= lv <= MAX_LEVEL:
        p.error(where, f"nivel {lv} fuera de 1–{MAX_LEVEL}")
        return
    t = targets(lv, m["tier"])
    attrs = m["attributes"]
    if not (isinstance(attrs, list) and len(attrs) == 4 and all(isinstance(a, int) for a in attrs)):
        p.error(where, "`attributes` son 4 números: [MIG, AGI, CHA, INT]")
        return
    if max(attrs) > t["attr_max"] or min(attrs) < -4:
        p.warn(where, f"atributos {attrs}: entre −4 y {t['attr_max']} a nivel {lv}")
    for s in m.get("saves", []):
        if s not in ATTRS:
            p.error(where, f"salvación «{s}» no es un atributo ({ATTRS})")

    # survivability: Health against Damage Reduction (each point of DR is about 4 hits less over 3 rounds), and the Defenses
    dr = max(m.get("pdr", 0), m.get("edr", 0), m.get("mdr", 0))
    if dr > t["dr_max"]:
        p.warn(where, f"RD {dr}: el máximo a nivel {lv} es {t['dr_max']}")
    lo, hi = round(t["hp"] * 0.6) - 4 * dr, math.ceil(t["hp"] * 1.35)
    if m["tier"] == "Minion":
        lo, hi = 1, t["hp"]
    if not lo <= m["hp"] <= hi:
        p.warn(where, f"PV {m['hp']}: un {m['tier']} de nivel {lv} tiene {t['hp']} (entre {max(1, lo)} y {hi}, con RD {dr})")
    if not t["pd_range"][0] - 1 <= m["pd"] <= t["pd_range"][1]:
        p.warn(where, f"PD {m['pd']}: a nivel {lv} va de {t['pd_range'][0]} a {t['pd_range'][1]} (objetivo {t['pd']})")
    if not t["ad_range"][0] - 1 <= m["ad"] <= t["ad_range"][1]:
        p.warn(where, f"AD {m['ad']}: a nivel {lv} va de {t['ad_range'][0]} a {t['ad_range'][1]} (objetivo {t['ad']})")
    # a monster high in Health and in both Defenses is too much (the pack: mix high with low)
    if m["hp"] > t["hp"] * 1.15 and m["pd"] > t["pd"] + 1 and m["ad"] > t["ad"] + 1:
        p.warn(where, "PV, PD y AD altos a la vez: bajá alguno")

    attack = m.get("attack", t["attack"])
    if abs(attack - t["attack"]) > 1:
        p.warn(where, f"Ataque {signed(attack)}: a nivel {lv} es {signed(t['attack'])} (±1)")
    if m.get("save_dc", 10 + attack) != 10 + attack:
        p.warn(where, f"CD {m['save_dc']}: es 10 + Ataque ({10 + attack})")
    speed = m.get("speed", 5)
    if not 0 <= speed <= 12:
        p.warn(where, f"Velocidad {speed}: entre 0 y 12")

    # actions: "(AP) Name: text", damage no more than the base of its level and tier, +1 for each AP above 1 (and the pack's +1 for weapons)
    for a in m["actions"] + m.get("legendary", []):
        if not ACTION.match(a):
            p.error(where, f"acción «{a[:40]}…»: se escribe «(AP) Nombre: texto»")
            continue
        cost = int(ACTION.match(a).group(1))
        for dmg in DAMAGE_RE.findall(a):
            if int(dmg[0]) > t["damage"] + cost:
                p.warn(where, f"«{a[:30]}…» hace {dmg[0]} de daño: el daño base a nivel {lv} ({m['tier']}) es {t['damage']}, +1 por PA extra")
    for e in m.get("enhancements", []):
        if not ENHANCE.match(e):
            p.error(where, f"mejora «{e[:40]}…»: se escribe «(+AP) Nombre: texto»")
    for r in m.get("reactions", []):
        if not ACTION.match(r):
            p.error(where, f"reacción «{r[:40]}…»: se escribe «(AP) Nombre: texto»")
    if not m.get("features"):
        p.warn(where, "sin rasgos: el pack pide al menos 1")
    for f in m.get("features", []):
        if ":" not in f:
            p.error(where, f"rasgo «{f[:40]}…»: se escribe «Nombre: texto»")
    for key in ("resistances", "vulnerabilities", "immunities"):
        for x in m.get(key, []):
            if x.split(" (")[0] not in DAMAGE:
                p.error(where, f"{key}: «{x}» no es un tipo de daño de DC20 ({', '.join(DAMAGE)})")
    for s in m.get("skills", []):
        name = re.sub(r"\s*[+−-]\d+$", "", s)
        if name not in SKILLS:
            p.warn(where, f"habilidad «{name}» no es una de DC20")
    if len(m["art"]) < 60:
        p.warn(where, "el prompt de arte es muy corto: describí cuerpo, pose, ropa o piel, y algún detalle")
    if m["tier"] in ("Boss", "Solo") and not m.get("legendary") and not m.get("lap", t["lap"]) == 0:
        p.warn(where, f"un {m['tier']} tiene Puntos de Acción Legendaria ({t['lap']}): dale acciones legendarias o `lap: 0`")


def read_sources() -> list[tuple[str, dict, str]]:
    """(pack, monster, where) of every file of tools/dc20/monsters/: starter.yaml to Core, the rest to the Bestiary."""
    out = []
    for f in sorted(SRC.glob("*.yaml")):
        try:
            data = yaml.safe_load(f.read_text(encoding="utf-8")) or {}
        except yaml.YAMLError as e:
            raise SystemExit(f"ERROR: {f.name} no es YAML válido (un texto con «: » va entre comillas):\n{e}")
        pack = "core" if f.stem == "starter" else "bestiary"
        for i, m in enumerate(data.get("monsters", [])):
            out.append((pack, m, f"{f.name} #{i + 1} {m.get('name', '?')}"))
    return out


# ------------------------------------------------------------------------------------------------ writing
def defense(v: int) -> str:
    return f"{v} ({v + 5}/{v + 10})"                 # the Heavy and Brutal Hit thresholds, as the pack prints them


def card(m: dict, pack: str) -> dict:
    t = targets(m["level"], m["tier"])
    mid = m["id"] if "id" in m else slug(m["name"])
    attack = m.get("attack", t["attack"])
    ap = m.get("ap", t["ap"])
    lap = m.get("lap", t["lap"])
    cm = t["cm"]
    attrs = dict(zip(ATTRS, m["attributes"]))
    saves = m.get("saves", [])
    attr_line = " · ".join(f"{SHORT[a]} {signed(v)}" + (f" ({signed(v + cm)})" if a in saves else "") for a, v in attrs.items())
    speed = m.get("speed", 5)
    move = ", ".join([f"{speed} Spaces", *m.get("movement", [])])

    fields = [{"label": "HP", "value": str(m["hp"])}, {"label": "PD", "value": defense(m["pd"])}, {"label": "AD", "value": defense(m["ad"])}]
    for k, label in (("pdr", "PDR"), ("edr", "EDR"), ("mdr", "MDR")):
        if m.get(k):
            fields.append({"label": label, "value": str(m[k])})
    fields += [{"label": "Attributes", "value": attr_line}, {"label": "Attack", "value": signed(attack)},
               {"label": "Save DC", "value": str(m.get("save_dc", 10 + attack))}, {"label": "Speed", "value": move},
               {"label": "Action Points", "value": str(ap) + (f" · Legendary {lap}" if lap else "") + (f" · Boss Points {m['boss_points']}" if m.get("boss_points") else "")}]
    for k, label in (("skills", "Skills"), ("resistances", "Resistances"), ("vulnerabilities", "Vulnerabilities"), ("immunities", "Immunities"),
                     ("condition_immunities", "Condition Immunities")):
        if m.get(k):
            fields.append({"label": label, "value": ", ".join(m[k])})
    for k, label in (("senses", "Senses"), ("languages", "Languages")):
        if m.get(k):
            fields.append({"label": label, "value": m[k]})

    text = [m["lore"].strip()]
    for key, head in (("features", "Features"), ("actions", f"Actions ({ap})"), ("enhancements", "Attack Enhancements"),
                      ("reactions", "Reactions"), ("legendary", f"Legendary Actions ({lap})")):
        if m.get(key):
            text += [head, *[f"• {x}" for x in m[key]]]
    if m.get("tactics"):
        text += ["Tactics", m["tactics"].strip()]

    subtitle = f"{m['size']} {m['type']} · Level {m['level']} {m['role']}" + ("" if m["tier"] == "Mid" else f" · {m['tier']}")
    art = f"{m['art'].strip().rstrip('.')}, {SIZE_WORDS[m['size']]}, {STYLE}"
    out = {"name": m["name"], "id": mid, "subtitle": subtitle, "source": m.get("source", "starter" if pack == "core" else "bestiary")}
    if m.get("page"):
        out["page"] = m["page"]
    out |= {"fields": fields, "description": "\n".join(text)}
    image = next((f"images/monsters/{mid}{ext}" for ext in (".png", ".jpg", ".jpeg", ".webp") if (PACKS / pack / "images" / "monsters" / f"{mid}{ext}").is_file()),
                 f"images/monsters/{mid}.png")
    out |= {"image": image, "art": art,
            "level": m["level"], "size": m["size"], "type": m["type"], "role": m["role"], "tier": m["tier"],
            "hp": m["hp"], "pd": m["pd"], "ad": m["ad"], "pdr": m.get("pdr", 0), "edr": m.get("edr", 0), "mdr": m.get("mdr", 0),
            **attrs, "combat_mastery": cm, "attack": attack, "save_dc": m.get("save_dc", 10 + attack), "speed": speed, "ap": ap, "lap": lap,
            "boss_points": m.get("boss_points", 0)}
    for k in ("senses", "languages", "tactics"):
        if m.get(k):
            out[k] = m[k].strip()
    out["lore"] = m["lore"].strip()
    for k in ("saves", "movement", "skills", "resistances", "vulnerabilities", "immunities", "condition_immunities", "features", "actions",
              "enhancements", "reactions", "legendary", "habitat"):
        if m.get(k):
            out[k] = list(m[k])
    return out


def scalar(v) -> str:
    return json.dumps(v, ensure_ascii=False)


def dump(v, indent=0) -> list[str]:
    """YAML as build.py writes it: every string double-quoted."""
    pad = " " * indent
    if isinstance(v, dict):
        lines = []
        for k, x in v.items():
            if isinstance(x, (dict, list)) and x:
                lines.append(f"{pad}{k}:")
                lines += dump(x, indent + 2)
            else:
                lines.append(f"{pad}{k}: {scalar(x)}")
        return lines
    lines = []
    for x in v:
        if isinstance(x, (dict, list)) and x:
            sub = dump(x, indent + 2)
            sub[0] = f"{pad}- {sub[0].lstrip()}"
            lines += sub
        else:
            lines.append(f"{pad}- {scalar(x)}")
    return lines


def write(path: Path, data, head: str = "") -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(head + "\n".join(dump(data)) + "\n", encoding="utf-8", newline="\n")


HEAD = "# Written by tools/dc20/monsters.py from tools/dc20/monsters/*.yaml: change those and run it again.\n"


def build(monsters: list[tuple[str, dict, str]]) -> None:
    by_pack: dict[str, list[dict]] = {"core": [], "bestiary": []}
    for pack, m, _ in monsters:
        by_pack[pack].append(card(m, pack))
    for pack, cards in by_pack.items():
        cards.sort(key=lambda c: (c["level"], c["name"]))
        write(PACKS / pack / "monsters.yaml", {"monsters": cards}, HEAD)
        print(f"  {pack}/monsters.yaml: {len(cards)}")
    write(PACKS / "bestiary" / "manifest.yaml", {
        "format": 1, "id": "bestiary", "name": "Skaldbok Bestiary", "system": "dc20", "version": "1.0", "author": "Skaldbok",
        "description": "Monsters for DC20 of levels 1 to 10, made with the Monster Starter Pack's rules (tools/dc20/monsters.py), each with "
                       "a prompt for its picture.",
        "sources": [{"key": "bestiary", "title": "Skaldbok Bestiary", "short": "Bestiary"}],
    }, HEAD)
    # the prompts, for ComfyUI: one a line, and with the file each picture goes to
    rows = []
    for pack, cards in by_pack.items():
        for c in cards:
            rows.append((c["id"], f"data/systems/dc20/packs/{pack}/images/monsters/{c['id']}.png", c["name"], c["art"]))
    ART.mkdir(parents=True, exist_ok=True)
    (ART / "prompts.txt").write_text("\n".join(r[3] for r in rows) + "\n", encoding="utf-8", newline="\n")
    with (ART / "prompts.csv").open("w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["id", "file", "name", "prompt"])
        w.writerows(rows)
    (ART / "negative.txt").write_text(NEGATIVE + "\n", encoding="utf-8", newline="\n")
    (ART / "style.txt").write_text(STYLE + "\n", encoding="utf-8", newline="\n")
    print(f"  art: {len(rows)} prompts in {ART.relative_to(ROOT).as_posix()}/")


def stats(monsters) -> None:
    ms = [m for _, m, _ in monsters]
    for key in ("level", "tier", "type", "role", "size"):
        c = Counter(m.get(key) for m in ms)
        print(f"{key}: " + ", ".join(f"{k} {v}" for k, v in sorted(c.items(), key=lambda x: str(x[0]))))
    print(f"total: {len(ms)}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--strict", action="store_true")
    ap.add_argument("--table", action="store_true")
    ap.add_argument("--stats", action="store_true")
    args = ap.parse_args()
    if args.table:
        print(table_markdown())
        return 0
    monsters = read_sources()
    if args.stats:
        stats(monsters)
        return 0
    p = Problems()
    seen: dict[str, str] = {}
    for pack, m, where in monsters:
        check(m, where, p)
        mid = m.get("id") or slug(m.get("name", ""))
        if mid in seen:
            p.error(where, f"el id «{mid}» ya lo tiene {seen[mid]}")
        seen[mid] = where
    for w in p.warnings:
        print("aviso:", w)
    for e in p.errors:
        print("ERROR:", e)
    print(f"{len(monsters)} monstruos, {len(p.errors)} errores, {len(p.warnings)} avisos")
    if p.errors or (args.strict and p.warnings):
        return 1
    if not args.check:
        build(monsters)
    return 0


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.exit(main())
