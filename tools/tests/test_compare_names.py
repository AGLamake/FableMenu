import csv
import json

from compare_names import (
    CASE,
    NOT_IN_CSV,
    NOT_IN_GAME,
    OTHER,
    QUOTES,
    SAME,
    character_name,
    classify,
    compare,
    find_quest_card,
    load_catalog,
    load_csv_names,
    main,
)


def name(en, ru=None):
    text = {"id": 1, "name": "TEXT", "text": en}
    if ru is not None:
        text["ru"] = ru
    return text


LINKS = {
    "source": "test",
    "links": {
        "items": {
            "OBJECT_GHOST_SWORD": {"name": name("Ghost Sword", "Меч-Призрак")},
            "OBJECT_SCIMITAR": {"name": name("Scimitar", "Кривая сабля")},
            "OBJECT_AXE_VILLAGER_01": {"name": name("Scimitar", "Кривая сабля")},
            "OBJECT_ROBE_UPPER": {"name": name("Will Upper Robe", "Мантия мага (верх)")},
            "OBJECT_NO_RU": {"name": name("Thing")},
            "OBJECT_ONLY_GAME": {"name": name("Apple", "Яблоко")},
        },
        "augmentations": {"OBJECT_MANA_AUG": {"name": name("Mana Augmentation", "«Мана»")}},
        "books": {"OBJECT_BOOK_X": {"title": name("The Arena", "«Арена»"), "body": name("...", "...")}},
        "cards": {"OBJECT_QUEST_CARD_ARENA": {"name": name("The Arena", "«Арена»"), "summary": name("s", "s")}},
        "creatures": {
            "CREATURE_BARMAN": {"name": name("Murray", "Мюррэй")},
            "CREATURE_GUILDMASTER": {"title": name("Guildmaster", "Магистр")},
        },
    },
}

QUESTS = {"cards": [
    {"card": "OBJECT_QUEST_CARD_ARENA", "script": "Q_Arena"},
    {"card": "OBJECT_DUMMY", "script": ""},
]}

CSV_OBJ = [
    "1,OBJECT_GHOST_SWORD,Меч призрак,,0",
    "2,OBJECT_SCIMITAR,Кривая сабля,,0",
    "3,OBJECT_AXE_VILLAGER_01,Кривая сабля (крестьянский топор 1),,0",
    "4,OBJECT_MANA_AUG,Мана,,0",
    "5,OBJECT_BOOK_X,Колизей,,0",
    "6,OBJECT_NO_RU,Штука,,0",
    "7,OBJECT_UNKNOWN,Неизвестное,,0",
    "8,OBJECT_ROBE_UPPER,Светлая мантия (верх),,0",
]
CSV_CRT = [
    "10,CREATURE_BARMAN,Трактирщик (Бауэрстоун),,0,0",
    "11,CREATURE_GUILDMASTER,Магистр гильдии,,0,0",
]

DATABASE = """
const char* szBuiltInQuests[] = {
    "Q_Arena",
    "Q_ArenaHoldingScript",
    "Gameflow",
};
const char* szCreatureWeapons[] = {
    "OBJECT_SCIMITAR",
    "OBJECT_MISSING_WEAPON",
};
"""


def make_tree(tmp_path):
    catalog = tmp_path / "catalog" / "text"
    catalog.mkdir(parents=True)
    (catalog / "links.json").write_text(json.dumps(LINKS, ensure_ascii=False), encoding="utf-8")
    (tmp_path / "catalog" / "quests.json").write_text(json.dumps(QUESTS), encoding="utf-8")
    data = tmp_path / "data"
    data.mkdir()
    (data / "obj.csv").write_text("﻿" + "\n".join(CSV_OBJ) + "\n", encoding="utf-8")
    (data / "crt.csv").write_text("\n".join(CSV_CRT) + "\n", encoding="utf-8")
    plugin = tmp_path / "src" / "plugin"
    plugin.mkdir(parents=True)
    (plugin / "Database.cpp").write_text(DATABASE, encoding="utf-8")
    return tmp_path


def by_name(rows):
    return {r["internal"]: r for r in rows}


def test_classify():
    assert classify("Меч-Призрак", "Меч-Призрак") == SAME
    assert classify("Мана", "«Мана»") == QUOTES
    assert classify("Меч призрак", "Меч-Призрак") == CASE
    assert classify("Колизей", "«Арена»") == OTHER


def test_character_name():
    assert character_name("Мюррэй", "Трактирщик (Бауэрстоун)") == "Мюррэй (трактирщик, Бауэрстоун)"
    assert character_name("Роббин", "Бард") == "Роббин (бард)"
    assert character_name("Скарлетт", "Скарлетт (цирюльник)") == "Скарлетт (цирюльник)"


def test_compare_kinds(tmp_path):
    root = make_tree(tmp_path)
    rows = by_name(compare(load_csv_names(root / "data"), load_catalog(root / "catalog" / "text")))

    assert rows["OBJECT_GHOST_SWORD"]["kind"] == CASE
    assert rows["OBJECT_GHOST_SWORD"]["proposal"] == "Меч-Призрак"
    assert rows["OBJECT_SCIMITAR"]["kind"] == SAME
    assert rows["OBJECT_AXE_VILLAGER_01"]["proposal"] == "Кривая сабля (крестьянский топор 1)"
    assert rows["OBJECT_AXE_VILLAGER_01"]["kind"] == SAME
    assert rows["OBJECT_ROBE_UPPER"]["proposal"] == "Мантия мага (верх)"
    assert rows["OBJECT_MANA_AUG"]["kind"] == QUOTES
    assert rows["OBJECT_BOOK_X"]["kind"] == OTHER
    assert rows["OBJECT_NO_RU"]["kind"] == NOT_IN_GAME
    assert rows["OBJECT_NO_RU"]["game_en"] == "Thing"
    assert rows["OBJECT_UNKNOWN"]["kind"] == NOT_IN_GAME
    assert rows["OBJECT_ONLY_GAME"]["kind"] == NOT_IN_CSV
    assert rows["OBJECT_QUEST_CARD_ARENA"]["kind"] == NOT_IN_CSV

    assert rows["CREATURE_BARMAN"]["proposal"] == "Мюррэй (трактирщик, Бауэрстоун)"
    assert rows["CREATURE_BARMAN"]["kind"] == OTHER
    assert rows["CREATURE_GUILDMASTER"]["proposal"] == "Магистр"


def test_find_quest_card():
    cards = {"Q_Arena": "CARD_ARENA", "Q_HeroSouls": "CARD_SOULS", "Q_HeroSoulsArena": "CARD_SOULS_ARENA"}
    assert find_quest_card("Q_Arena", cards) == ("CARD_ARENA", "card")
    assert find_quest_card("Q_HeroSoulsArenaExtra", cards) == ("CARD_SOULS_ARENA", "card via Q_HeroSoulsArena")
    assert find_quest_card("Gameflow", cards) is None


def test_main_writes_reports(tmp_path, capsys):
    root = make_tree(tmp_path)
    out = root / "out"
    code = main([
        "--data", str(root / "data"),
        "--catalog", str(root / "catalog" / "text"),
        "--src", str(root / "src"),
        "--out", str(out),
    ])
    assert code == 0

    with (out / "names_review.csv").open(encoding="utf-8-sig") as f:
        header = next(csv.reader(f))
    assert header == ["internal", "list", "current_ru", "game_en", "game_ru", "proposal", "kind"]

    quests = by_name(csv.DictReader((out / "quests_review.csv").open(encoding="utf-8-sig")))
    assert quests["Q_Arena"]["game_ru"] == "«Арена»"
    assert quests["Q_ArenaHoldingScript"]["match"] == "card via Q_Arena"
    assert quests["Gameflow"]["source"] == ""

    weapons = by_name(csv.DictReader((out / "weapons_review.csv").open(encoding="utf-8-sig")))
    assert weapons["OBJECT_SCIMITAR"]["game_ru"] == "Кривая сабля"
    assert weapons["OBJECT_MISSING_WEAPON"]["source"] == ""

    printed = capsys.readouterr().out
    assert "quests: 2 of 3" in printed
    assert "creature weapons: 1 of 2" in printed
