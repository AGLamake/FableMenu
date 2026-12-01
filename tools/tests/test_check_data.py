from check_data import check_code_lists, check_csv

ROWS = (
    "125,NULLDEF_OBJECT,СБОЙ,СБОЙ (вылетает игра),1\n"
    '288,OBJECT_TREE_TEMPLATE,Шаблон дерева,"Ничего не появляется, сбоя нет",0\n'
)


def write(tmp_path, text, bom=False):
    path = tmp_path / "obj.csv"
    path.write_text(("﻿" if bom else "") + text, encoding="utf-8")
    return path


def test_csv_quoted_comma_ok(tmp_path):
    assert check_csv(write(tmp_path, ROWS)) == []


def test_csv_bom_ok(tmp_path):
    assert check_csv(write(tmp_path, ROWS, bom=True)) == []


def test_csv_duplicate_id(tmp_path):
    errors = check_csv(write(tmp_path, ROWS + "125,OBJECT_OTHER,Другой,Ландшафт,0\n"))
    assert len(errors) == 1
    assert "obj.csv:3:" in errors[0]
    assert "125" in errors[0]


def test_csv_wrong_columns(tmp_path):
    errors = check_csv(write(tmp_path, ROWS + "300,OBJECT_SHORT,Короткая,0\n"))
    assert len(errors) == 1
    assert "obj.csv:3:" in errors[0]


def test_csv_bad_id_and_empty_name(tmp_path):
    errors = check_csv(write(tmp_path, ROWS + "abc,,Без имени,Ландшафт,0\n"))
    assert len(errors) == 2


def test_csv_not_utf8(tmp_path):
    path = tmp_path / "obj.csv"
    path.write_bytes("1,NAME,Имя\n".encode("cp1251"))
    errors = check_csv(path)
    assert len(errors) == 1
    assert "UTF-8" in errors[0]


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
    data, src = write_code_list(tmp_path, "0,OBJECT_STICK,Палка\n1,OBJECT_SWORD,Меч\n")
    assert check_code_lists(data, src) == []


def test_code_list_wrong_name_and_range(tmp_path):
    data, src = write_code_list(tmp_path, "1,OBJECT_STICK,Палка\n5,OBJECT_AXE,Топор\n")
    errors = check_code_lists(data, src)
    assert len(errors) == 2
    assert "weapons.csv:1:" in errors[0] and "OBJECT_SWORD" in errors[0]
    assert "weapons.csv:2:" in errors[1] and "outside" in errors[1]


def test_code_list_missing_array(tmp_path):
    data, src = write_code_list(tmp_path, "0,OBJECT_STICK,Палка\n")
    (data / "quests.csv").write_text("0,Q_Test,Задание\n", encoding="utf-8")
    errors = check_code_lists(data, src)
    assert len(errors) == 1
    assert "szBuiltInQuests" in errors[0]
