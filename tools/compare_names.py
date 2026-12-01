"""Compare the names in data/*.csv with the Russian version of the game.

Input: the CSV lists and the game text catalog (links.json with
creatures/items/cards/... entries, each with `text` (English) and `ru`;
quests.json next to the text folder links quest scripts to their cards).

Output: tools/out/names_review.csv with one row per name: internal name,
list, current ru, game en, game ru, proposal and the kind of difference.
Proposals follow docs/design/2026-11-30-translation-scope.md: items,
abilities, weapons and quests take the game name; characters with a personal
name become "Name (role, place)" built from the current role.

Also reports how many built-in quests (szBuiltInQuests) and creature weapons
(szCreatureWeapons) from src/plugin/Database.cpp have a name in the game:
tools/out/quests_review.csv, tools/out/weapons_review.csv.

Usage: compare_names.py [--lang lang/ru] [--catalog D:/code/Fable2D/docs/catalog/text]
                        [--src src] [--out tools/out]
"""

import argparse
import csv
import json
import re
import sys
from collections import Counter
from pathlib import Path

DEFAULT_CATALOG = Path("D:/code/Fable2D/docs/catalog/text")

SAME = "совпадает"
CASE = "регистр-пунктуация"
QUOTES = "кавычки"
OTHER = "другое слово"
NOT_IN_CSV = "нет в CSV"
NOT_IN_GAME = "нет в игре"

# catalog categories whose names are taken as is
NAMED_CATEGORIES = ("items", "books", "augmentations", "cards", "hero_titles")
# the field that holds the display name in each category
NAME_FIELD = {"books": "title"}
# lists where a missing game name is worth reporting
GAME_LISTS = ("obj", "crt")

QUOTE_CHARS = "«»\"'„“”"


def load_csv_names(lang_dir: Path) -> dict[str, tuple[str, str]]:
    """internal name -> (list name, current translation) from lang/<code>/*.csv."""
    names = {}
    for path in sorted(lang_dir.glob("*.csv")):
        with path.open(encoding="utf-8-sig", newline="") as f:
            for row in csv.reader(f):
                if len(row) >= 2 and row[0]:
                    names.setdefault(row[0], (path.stem, row[1]))
    return names


def load_catalog(catalog_dir: Path) -> dict[str, dict]:
    """internal name -> {category, en, ru[, personal]} from links.json."""
    links = json.loads((catalog_dir / "links.json").read_text(encoding="utf-8"))["links"]
    entries = {}

    def add(key, category, text, **extra):
        en, ru = (text or {}).get("text", ""), (text or {}).get("ru", "")
        if en or ru:
            entries.setdefault(key, {"category": category, "en": en, "ru": ru, **extra})

    for category in NAMED_CATEGORIES:
        field = NAME_FIELD.get(category, "name")
        for key, value in links.get(category, {}).items():
            add(key, category, value.get(field))
    for key, value in links.get("creatures", {}).items():
        if value.get("name", {}).get("ru"):
            add(key, "creatures", value["name"], personal=True)
        else:
            add(key, "creatures", value.get("title") or value.get("name"))
    return entries


def strip_quotes(text: str) -> str:
    return text.strip().strip(QUOTE_CHARS).strip()


def normalize(text: str) -> str:
    text = strip_quotes(text).casefold().replace("ё", "е")
    return re.sub(r"[\W_]+", "", text)


def classify(current: str, proposal: str) -> str:
    if current == proposal:
        return SAME
    if strip_quotes(current) == strip_quotes(proposal):
        return QUOTES
    if normalize(current) == normalize(proposal):
        return CASE
    return OTHER


def character_name(name: str, current: str) -> str:
    """'Мюррэй' + 'Трактирщик (Бауэрстоун)' -> 'Мюррэй (трактирщик, Бауэрстоун)'."""
    if not current or normalize(current).startswith(normalize(name)):
        return current or name
    m = re.match(r"^(.*?)\s*\((.*)\)\s*$", current)
    role, place = (m.group(1), m.group(2)) if m else (current, "")
    role = role.strip()
    if role[:1].isupper() and not role[1:2].isupper():
        role = role[0].lower() + role[1:]
    details = ", ".join(part for part in (role, place.strip()) if part)
    return f"{name} ({details})" if details else name


def proposal_for(entry: dict, current: str) -> str:
    if entry["category"] == "creatures" and entry.get("personal"):
        return character_name(entry["ru"], current)
    # keep a clarification that tells variants apart: "Кривая сабля (крестьянский топор 1)"
    m = re.match(r"^.*\S\s+(\([^()]*\))$", current)
    suffix = m.group(1) if m and not entry["ru"].endswith(m.group(1)) else ""
    return f"{entry['ru']} {suffix}".strip()


def compare(csv_names: dict, catalog: dict) -> list[dict]:
    rows = []
    for internal, (list_name, current) in sorted(csv_names.items()):
        entry = catalog.get(internal)
        if entry is None or not entry["ru"]:
            if list_name in GAME_LISTS or entry:
                en = entry["en"] if entry else ""
                rows.append(_row(internal, list_name, current, en, "", "", NOT_IN_GAME))
            continue
        proposal = proposal_for(entry, current)
        rows.append(_row(internal, list_name, current, entry["en"], entry["ru"], proposal,
                         classify(current, proposal)))
    for internal, entry in sorted(catalog.items()):
        if internal not in csv_names and entry["ru"]:
            rows.append(_row(internal, entry["category"], "", entry["en"], entry["ru"],
                             proposal_for(entry, ""), NOT_IN_CSV))
    return rows


def _row(internal, list_name, current, en, ru, proposal, kind) -> dict:
    return {
        "internal": internal,
        "list": list_name,
        "current_ru": current,
        "game_en": en,
        "game_ru": ru,
        "proposal": proposal,
        "kind": kind,
    }


def read_c_array(source: str, name: str) -> list[str]:
    m = re.search(r"\b" + re.escape(name) + r"\s*\[\s*\]\s*=\s*\{(.*?)\};", source, re.S)
    if not m:
        raise ValueError(f"array {name} not found")
    return re.findall(r'"([^"]*)"', m.group(1))


def quest_cards(catalog_dir: Path) -> dict[str, str]:
    """quest script -> card, from quests.json next to the text catalog."""
    path = catalog_dir.parent / "quests.json"
    if not path.exists():
        return {}
    cards = json.loads(path.read_text(encoding="utf-8")).get("cards", [])
    return {c["script"]: c["card"] for c in cards if c.get("script")}


def find_quest_card(script: str, cards: dict[str, str]) -> tuple[str, str] | None:
    """(card, how) for a quest script; helper scripts like Q_ArenaHoldingScript
    get the card of the longest known script they start with."""
    if script in cards:
        return cards[script], "card"
    parents = [s for s in cards if script.startswith(s)]
    if parents:
        parent = max(parents, key=len)
        return cards[parent], f"card via {parent}"
    return None


def coverage(names: list[str], lookup) -> list[dict]:
    rows = []
    for name in dict.fromkeys(names):
        found = lookup(name)
        rows.append({
            "internal": name,
            "source": found[0] if found else "",
            "game_en": found[1]["en"] if found else "",
            "game_ru": found[1]["ru"] if found else "",
            "match": found[2] if found else "",
        })
    return rows


def write_csv(path: Path, rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8-sig", newline="") as f:
        if rows:
            writer = csv.DictWriter(f, fieldnames=list(rows[0]))
            writer.writeheader()
            writer.writerows(rows)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Compare CSV names with the Russian game text")
    parser.add_argument("--lang", type=Path, default=Path("lang/ru"))
    parser.add_argument("--catalog", type=Path, default=DEFAULT_CATALOG)
    parser.add_argument("--src", type=Path, default=Path("src"))
    parser.add_argument("--out", type=Path, default=Path("tools/out"))
    args = parser.parse_args(argv)

    catalog = load_catalog(args.catalog)
    rows = compare(load_csv_names(args.lang), catalog)
    write_csv(args.out / "names_review.csv", rows)

    print(f"names: {len(rows)} -> {args.out / 'names_review.csv'}")
    for kind, count in Counter(r["kind"] for r in rows).most_common():
        print(f"  {kind}: {count}")

    database = args.src / "plugin" / "Database.cpp"
    if database.exists():
        source = database.read_text(encoding="utf-8", errors="replace")
        cards = quest_cards(args.catalog)

        def find_quest(script):
            found = find_quest_card(script, cards)
            if found and found[0] in catalog:
                return found[0], catalog[found[0]], found[1]
            return None

        def find_weapon(name):
            return (name, catalog[name], "item") if name in catalog else None

        for title, array, lookup, out in (
            ("quests", "szBuiltInQuests", find_quest, "quests_review.csv"),
            ("creature weapons", "szCreatureWeapons", find_weapon, "weapons_review.csv"),
        ):
            found = coverage(read_c_array(source, array), lookup)
            write_csv(args.out / out, found)
            direct = sum(1 for r in found if r["match"] in ("card", "item"))
            named = sum(1 for r in found if r["source"])
            print(f"{title}: {named} of {len(found)} have a game name ({direct} directly)"
                  f" -> {args.out / out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
