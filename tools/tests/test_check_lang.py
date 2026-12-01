import pytest

from check_lang import check_bom_section, compare_langs, parse_ini


def test_ini_bom_first_section(tmp_path):
    path = tmp_path / "ru.ini"
    path.write_text("﻿[Preload]\nnot_ready=x", encoding="utf-8")
    assert parse_ini(path) == {"Preload": {"not_ready": "x"}}


def test_ini_comments_skipped(tmp_path):
    path = tmp_path / "ru.ini"
    path.write_text("[Menu]\n; Settings\nmenu_settings=Настройки \n\n", encoding="utf-8")
    assert parse_ini(path) == {"Menu": {"menu_settings": "Настройки"}}


def test_ini_duplicate_key(tmp_path):
    path = tmp_path / "ru.ini"
    path.write_text("[Menu]\nmenu_help=a\nmenu_help=b\n", encoding="utf-8")
    with pytest.raises(ValueError, match="menu_help"):
        parse_ini(path)


def test_compare_missing_key():
    base = {"Menu": {"menu_settings": "Settings", "menu_help": "Help"}}
    other = {"Menu": {"menu_settings": "Настройки"}}
    errors = compare_langs(base, other)
    assert len(errors) == 1
    assert "menu_help" in errors[0]


def test_compare_extra_key():
    base = {"Menu": {"menu_help": "Help"}}
    other = {"Menu": {"menu_help": "Помощь"}, "Window": {"main_window": "x"}}
    errors = compare_langs(base, other)
    assert len(errors) == 1
    assert "main_window" in errors[0]


def test_compare_placeholder_mismatch():
    base = {"Items": {"count": "%s pcs"}}
    other = {"Items": {"count": "%d шт"}}
    errors = compare_langs(base, other)
    assert len(errors) == 1
    assert "count" in errors[0]


def test_compare_placeholders_ok():
    base = {"Items": {"speed": "Speed %.2f (%d%%)"}}
    other = {"Items": {"speed": "Скорость %.2f (%d%%)"}}
    assert compare_langs(base, other) == []


def test_bom_section_on_first_line(tmp_path):
    path = tmp_path / "ru.ini"
    path.write_bytes("\ufeff[Preload]\nnot_ready=x\n".encode("utf-8"))
    assert len(check_bom_section(path)) == 1


def test_bom_comment_first_ok(tmp_path):
    path = tmp_path / "ru.ini"
    path.write_bytes("\ufeff; comment\n[Preload]\nnot_ready=x\n".encode("utf-8"))
    assert check_bom_section(path) == []
