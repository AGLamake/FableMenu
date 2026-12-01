from check_data import check_code_lists, check_data_csv, check_lang_csv, check_lang_dirs, main

ROWS = (
    "125,NULLDEF_OBJECT,1\n"
    "288,OBJECT_TREE_TEMPLATE,0\n"
)


def write(path, text, bom=False):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(("﻿" if bom else "") + text, encoding="utf-8")
    return path


def test_data_csv_ok(tmp_path):
    assert check_data_csv(write(tmp_path / "obj.csv", ROWS)) == []


def test_data_csv_bom_ok(tmp_path):
    assert check_data_csv(write(tmp_path / "obj.csv", ROWS, bom=True)) == []


def test_data_csv_two_columns_ok(tmp_path):
    assert check_data_csv(write(tmp_path / "factions.csv", "0,NULLDEF_FACTION\n1,FACTION_HERO\n")) == []


def test_data_csv_duplicate_id(tmp_path):
    errors = check_data_csv(write(tmp_path / "obj.csv", ROWS + "125,OBJECT_OTHER,0\n"))
    assert len(errors) == 1
    assert "obj.csv:3:" in errors[0]
    assert "125" in errors[0]


def test_data_csv_duplicate_internal_allowed(tmp_path):
    # quests.csv indexes an array in the code that repeats a script name
    assert check_data_csv(write(tmp_path / "quests.csv", "0,Q_Training\n1,Q_Training\n")) == []


def test_data_csv_wrong_columns(tmp_path):
    errors = check_data_csv(write(tmp_path / "obj.csv", ROWS + "300,OBJECT_SHORT\n"))
    assert len(errors) == 1
    assert "obj.csv:3:" in errors[0]


def test_data_csv_too_many_columns(tmp_path):
    errors = check_data_csv(write(tmp_path / "crt.csv", "1,CREATURE_A,0,0,Название\n"))
    assert len(errors) == 1


def test_data_csv_bad_flag(tmp_path):
    errors = check_data_csv(write(tmp_path / "crt.csv", "1,CREATURE_A,0,0\n2,CREATURE_B,да,0\n"))
    assert len(errors) == 1
    assert "crt.csv:2:" in errors[0]


def test_data_csv_bad_id_and_empty_name(tmp_path):
    errors = check_data_csv(write(tmp_path / "obj.csv", ROWS + "abc,,0\n"))
    assert len(errors) == 2


def test_data_csv_not_utf8(tmp_path):
    path = tmp_path / "obj.csv"
    path.write_bytes("1,NAME\n".encode("cp1251") + "Имя".encode("cp1251"))
    errors = check_data_csv(path)
    assert len(errors) == 1
    assert "UTF-8" in errors[0]


KNOWN = {"NULLDEF_OBJECT", "OBJECT_TREE_TEMPLATE"}


def test_lang_csv_ok(tmp_path):
    path = write(tmp_path / "obj.csv", 'NULLDEF_OBJECT,СБОЙ,СБОЙ (вылетает игра)\nOBJECT_TREE_TEMPLATE,Шаблон дерева\n')
    assert check_lang_csv(path, KNOWN) == []


def test_lang_csv_bom_quoted_ok(tmp_path):
    path = write(tmp_path / "obj.csv", 'OBJECT_TREE_TEMPLATE,Шаблон дерева,"Ничего не появляется, сбоя нет"\n', bom=True)
    assert check_lang_csv(path, KNOWN) == []


def test_lang_csv_unknown_name(tmp_path):
    path = write(tmp_path / "obj.csv", "OBJECT_TREE_TEMPLATE,Дерево\nOBJECT_GONE,Пропавший\n")
    errors = check_lang_csv(path, KNOWN)
    assert len(errors) == 1
    assert "obj.csv:2:" in errors[0] and "OBJECT_GONE" in errors[0]


def test_lang_csv_duplicate_name(tmp_path):
    path = write(tmp_path / "obj.csv", "OBJECT_TREE_TEMPLATE,Дерево\nOBJECT_TREE_TEMPLATE,Ещё дерево\n")
    errors = check_lang_csv(path, KNOWN)
    assert len(errors) == 1
    assert "obj.csv:2:" in errors[0]


def test_lang_csv_empty_translation(tmp_path):
    path = write(tmp_path / "obj.csv", "OBJECT_TREE_TEMPLATE,\n")
    assert len(check_lang_csv(path, KNOWN)) == 1


def test_lang_csv_too_many_columns(tmp_path):
    path = write(tmp_path / "obj.csv", "OBJECT_TREE_TEMPLATE,Дерево,заметка,лишнее\n")
    assert len(check_lang_csv(path, KNOWN)) == 1


def make_tree(tmp_path):
    data = tmp_path / "data"
    lang = tmp_path / "lang"
    write(data / "obj.csv", ROWS)
    write(lang / "ru" / "lang.ini", "; comment\n[Info]\nname=Русский\n")
    write(lang / "ru" / "obj.csv", "NULLDEF_OBJECT,СБОЙ\n")
    return data, lang


def test_lang_dirs_ok(tmp_path):
    data, lang = make_tree(tmp_path)
    assert check_lang_dirs(data, lang) == []


def test_lang_without_data_file(tmp_path):
    data, lang = make_tree(tmp_path)
    write(lang / "ru" / "brain.csv", "BRAIN_NULL,Пустой\n")
    errors = check_lang_dirs(data, lang)
    assert len(errors) == 1
    assert "brain.csv" in errors[0]


def test_lang_dirs_check_names(tmp_path):
    data, lang = make_tree(tmp_path)
    write(lang / "de" / "obj.csv", "OBJECT_GONE,Weg\n")
    errors = check_lang_dirs(data, lang)
    assert len(errors) == 1
    assert "de" in errors[0]


def test_main_with_lang(tmp_path, capsys):
    data, lang = make_tree(tmp_path)
    assert main(["check_data.py", str(data), "--lang", str(lang)]) == 0
    write(lang / "ru" / "obj.csv", "OBJECT_GONE,Пропавший\n")
    assert main(["check_data.py", str(data), "--lang", str(lang)]) == 1
    assert "OBJECT_GONE" in capsys.readouterr().out


def write_code_list(tmp_path, rows):
    data = tmp_path / "data"
    src = tmp_path / "src"
    data.mkdir()
    src.mkdir()
    (src / "Database.cpp").write_text(
        'const char* szCreatureWeapons[] = {\n    "OBJECT_STICK",\n    "OBJECT_SWORD",\n};\n',
        encoding="utf-8")
    (data / "weapons.csv").write_text(rows, encoding="utf-8")
    return data, src


def test_code_list_ok(tmp_path):
    data, src = write_code_list(tmp_path, "0,OBJECT_STICK\n1,OBJECT_SWORD\n")
    assert check_code_lists(data, src) == []


def test_code_list_wrong_name_and_range(tmp_path):
    data, src = write_code_list(tmp_path, "1,OBJECT_STICK\n5,OBJECT_AXE\n")
    errors = check_code_lists(data, src)
    assert len(errors) == 2
    assert "weapons.csv:1:" in errors[0] and "OBJECT_SWORD" in errors[0]
    assert "weapons.csv:2:" in errors[1] and "outside" in errors[1]


def test_code_list_missing_array(tmp_path):
    data, src = write_code_list(tmp_path, "0,OBJECT_STICK\n")
    (data / "quests.csv").write_text("0,Q_Test\n", encoding="utf-8")
    errors = check_code_lists(data, src)
    assert len(errors) == 1
    assert "szBuiltInQuests" in errors[0]
