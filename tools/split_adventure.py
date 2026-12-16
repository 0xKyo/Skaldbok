"""Splits a book adventure that was made as a Dragonbane pack (tools/mistyvale.py) into its two parts (docs/ADVENTURES.md):

  data/adventures/<id>/                    the adventure, of no game system: adventure.yaml, tables.yaml, its pictures, its texts, and
                                           cast.yaml: its NPCs and monsters as a profile (name, kind, category, description, picture) and
                                           which stat block each game system gives them ("stats": {system: content key})
  data/systems/dragonbane/packs/<id>/      what Dragonbane plays them with: the stat blocks (creatures.yaml) and their pictures

The nodes of the adventure name the cast by its id ("hardy") instead of a Dragonbane key ("mistyvale/monster/hardy"). The creatures the
adventure takes from Dragonbane's Core ("core/monster/adventure-scouts") get a profile in the cast too.

    python tools/split_adventure.py [id]          (default: mistyvale; run it once, on the pack as mistyvale.py writes it)
"""
from __future__ import annotations

import csv
import io
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SYSTEM = "dragonbane"
PACKS = ROOT / "data" / "systems" / SYSTEM / "packs"
PROFILE = ("name", "kind", "category", "description", "image")        # what a profile keeps of a creature
LOC = re.compile(r"LOC_[A-Z0-9_]+")


def kebab(creature_id: str) -> str:
    """creature_adventureScouts -> adventure-scouts (what the content store makes of an id: the key's last part)."""
    name = creature_id.split("_", 1)[1] if "_" in creature_id else creature_id      # (as ContentStore's keyPartOfId: a "-" before each capital)
    name = "".join("-" + c if c.isupper() and i > 0 else c for i, c in enumerate(name))
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


def creatures(path: Path) -> dict[str, dict[str, str]]:
    """The creatures of a creature file, by key: the scalar fields of a profile. The files are the program's own output, one shape."""
    out: dict[str, dict[str, str]] = {}
    current: dict[str, str] | None = None
    for line in path.read_text(encoding="utf-8").splitlines():
        if m := re.match(r"^  - id: (\S+)\s*$", line):
            current = {"id": m.group(1)}
            out[kebab(m.group(1))] = current
        elif current is not None and (m := re.match(r"^    ([a-z_]+): (.+?)\s*$", line)) and m.group(1) in PROFILE:
            current[m.group(1)] = m.group(2)
    return out


def read_csv(path: Path) -> dict[str, str]:
    if not path.exists():
        return {}
    rows = csv.reader(io.StringIO(path.read_text(encoding="utf-8")))
    next(rows, None)
    return {r[0]: r[1] for r in rows if len(r) >= 2}


def write_csv(path: Path, texts: dict[str, str], keys: list[str]) -> None:
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator="\n")
    w.writerow(["key", "text"])
    for k in keys:
        if k in texts:
            w.writerow([k, texts[k]])
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(buf.getvalue(), encoding="utf-8", newline="\n")


def keys_in(*paths: Path) -> list[str]:
    seen: dict[str, None] = {}
    for p in paths:
        if p.exists():
            for k in LOC.findall(p.read_text(encoding="utf-8")):
                seen.setdefault(k, None)
    return list(seen)


def git_mv(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["git", "mv", str(src), str(dst)], cwd=ROOT, check=True)


def main(adventure_id: str) -> int:
    pack = PACKS / adventure_id
    out = ROOT / "data" / "adventures" / adventure_id
    if not (pack / "adventure.yaml").exists():
        print(f"{pack} has no adventure.yaml: nothing to split (already done?)")
        return 1
    if out.exists():
        print(f"{out} already exists")
        return 1

    own = creatures(pack / "creatures.yaml")
    core = creatures(PACKS / "core" / "creatures.yaml")
    text = (pack / "adventure.yaml").read_text(encoding="utf-8")

    # ---- the cast: every creature the nodes name, as a profile with the stat block Dragonbane gives it
    cast: dict[str, dict[str, str]] = {}          # cast id -> profile (and "stats")
    rename: dict[str, str] = {}                   # Dragonbane key -> cast id
    core_images: list[tuple[Path, str]] = []
    for key in dict.fromkeys(re.findall(r"\b(?:core|" + re.escape(adventure_id) + r")/monster/[a-z0-9-]+", text)):
        pack_id, _, slug = key.split("/")
        found = (own if pack_id == adventure_id else core).get(slug)
        if found is None:
            print(f"  ! {key}: no such creature")
            return 1
        cast_id = slug.removeprefix("adventure-") if pack_id == "core" else slug
        if cast_id in cast and cast[cast_id]["stats"] != key:
            cast_id = slug
        profile = {k: found[k] for k in PROFILE if k in found}
        if pack_id == "core" and "image" in profile:           # Core's picture: the adventure keeps a copy of its own
            name = Path(profile["image"]).name
            core_images.append((PACKS / "core" / profile["image"], "images/cast/" + name))
            profile["image"] = "images/cast/" + name
        profile["stats"] = key
        cast[cast_id] = profile
        rename[key] = cast_id
    print(f"cast: {len(cast)} ({sum(1 for p in cast.values() if p['stats'].startswith('core/'))} from Core)")

    # ---- the adventure's folder: its document, its tables, its pictures and texts move; the cast's pictures are copied (the stat blocks keep theirs)
    out.mkdir(parents=True)
    used_by_stats = {v["image"] for v in own.values() if "image" in v}
    git_mv(pack / "adventure.yaml", out / "adventure.yaml")
    if (pack / "tables.yaml").exists():
        git_mv(pack / "tables.yaml", out / "tables.yaml")
    for f in sorted((pack / "images").rglob("*")):
        if not f.is_file():
            continue
        rel = f.relative_to(pack).as_posix()
        if rel in used_by_stats:
            (out / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(f, out / rel)
        else:
            git_mv(f, out / rel)
    for src, rel in core_images:
        (out / rel).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, out / rel)
    if (pack / "i18n" / "es" / "images").exists():
        for f in sorted((pack / "i18n" / "es" / "images").rglob("*")):
            if f.is_file():
                git_mv(f, out / f.relative_to(pack))

    # adventure.yaml: the nodes name the cast
    doc = (out / "adventure.yaml").read_text(encoding="utf-8")
    for key, cast_id in rename.items():
        doc = re.sub(r"(?m)^(\s*- )" + re.escape(key) + r"\s*$", r"\g<1>" + cast_id, doc)
    (out / "adventure.yaml").write_text(doc, encoding="utf-8", newline="\n")

    lines = ["# The adventure's NPCs and monsters, of no game system (docs/ADVENTURES.md): who they are, and the stat block each system gives",
             "# them (stats: {system: the key of a creature of that system's content}). A system with none shows the profile alone.", "cast:"]
    for cast_id, p in cast.items():
        lines.append(f"  - id: {cast_id}")
        for k in PROFILE:
            if k in p:
                lines.append(f"    {k}: {p[k]}")
        lines += ["    stats:", f"      {SYSTEM}: {p['stats']}"]
    (out / "cast.yaml").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")

    # manifests: the adventure's is of any system; the pack's says it holds the stat blocks
    manifest = (pack / "manifest.yaml").read_text(encoding="utf-8")
    adv_manifest = re.sub(r"(?m)^system: .*$", "system: any", manifest)
    adv_manifest = re.sub(r"(?m)^description: .*$", 'description: "The Misty Vale adventure, parsed from the PDF: its chapters, locations, NPCs, '
                          'sidebars, maps and tables. Of no game system: each system gives its NPCs and monsters their stat blocks."', adv_manifest)
    (out / "manifest.yaml").write_text(adv_manifest, encoding="utf-8", newline="\n")
    pack_manifest = re.sub(r"(?m)^description: .*$", 'description: "The NPCs and monsters of The Misty Vale for Dragonbane: their stat blocks. '
                           'The adventure itself is in data/adventures/mistyvale."', manifest)
    (pack / "manifest.yaml").write_text(pack_manifest, encoding="utf-8", newline="\n")
    es_manifest = pack / "i18n" / "es" / "manifest.yaml"
    if es_manifest.exists():
        (out / "i18n" / "es").mkdir(parents=True, exist_ok=True)
        shutil.copy2(es_manifest, out / "i18n" / "es" / "manifest.yaml")

    # texts: each folder keeps the ones its files use
    adv_keys = keys_in(out / "adventure.yaml", out / "tables.yaml", out / "cast.yaml", out / "manifest.yaml")
    pack_keys = keys_in(pack / "creatures.yaml", pack / "manifest.yaml")
    for lang in ("en", "es"):
        texts = read_csv(PACKS / "core" / "i18n" / f"{lang}.csv") | read_csv(pack / "i18n" / f"{lang}.csv")
        missing = [k for k in adv_keys if k not in texts]
        if missing:
            print(f"  ! {lang}: {len(missing)} texts not found, e.g. {missing[:3]}")
        write_csv(out / "i18n" / f"{lang}.csv", texts, adv_keys)
        write_csv(pack / "i18n" / f"{lang}.csv", read_csv(pack / "i18n" / f"{lang}.csv"), pack_keys)
    print(f"texts: {len(adv_keys)} for the adventure, {len(pack_keys)} for the stat blocks")
    print(f"done: {out.relative_to(ROOT)} and {pack.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "mistyvale"))
