from check_data import check_csv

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
