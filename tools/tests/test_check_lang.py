import pytest

from check_lang import check_bom_section, code_keys, compare_code, compare_langs, main, parse_ini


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


CODE = '''
  ImGui::Text(GetLang().ReadString("Menu", "menu_help", "Help").c_str());
  ImGui::Text(GetLang()
                  .ReadString(
                      "Quest", "quest_note",
                      "NOTE: changes might break "
                      "your save (%d)")
                  .c_str());
  ImGui::MenuItem(GetLang()
                      .ReadString("Menu", "menu_about_version" FABLEMENU_VERSION,
                                  "Version: " FABLEMENU_VERSION)
                      .c_str());
  std::string language = user.ReadString("Settings", "Language", "");
'''


def write_src(tmp_path):
    src = tmp_path / "src"
    src.mkdir()
    (src / "Menu.cpp").write_text(CODE, encoding="utf-8")
    return src


def test_code_keys_multiline_and_glued(tmp_path):
    keys, errors = code_keys(write_src(tmp_path))
    assert keys == {
        ("Menu", "menu_help"): "Help",
        ("Quest", "quest_note"): "NOTE: changes might break your save (%d)",
    }
    assert len(errors) == 1
    assert "menu_about_version" in errors[0]


def test_compare_code_missing_and_unused():
    code = {("Menu", "menu_help"): "Help", ("Menu", "menu_settings"): "Settings"}
    lang = {"Menu": {"menu_help": "\u041f\u043e\u043c\u043e\u0449\u044c", "menu_old": "\u0421\u0442\u0430\u0440\u043e\u0435"}}
    errors = compare_code(code, lang)
    assert errors == ["[Menu] menu_settings: missing", "[Menu] menu_old: not used in code"]


def test_compare_code_placeholders():
    code = {("Quest", "quest_count"): "Quests: %d"}
    lang = {"Quest": {"quest_count": "\u0417\u0430\u0434\u0430\u043d\u0438\u0439: %s"}}
    errors = compare_code(code, lang)
    assert len(errors) == 1
    assert "placeholders" in errors[0]


def write_lang(lang_dir, code, text):
    folder = lang_dir / code
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "lang.ini").write_text(text, encoding="utf-8")


def write_code(tmp_path):
    src = tmp_path / "src"
    src.mkdir()
    (src / "Menu.cpp").write_text(
        'GetLang().ReadString("Menu", "menu_help", "Help");\n', encoding="utf-8")
    return src


def test_info_name_required(tmp_path, capsys):
    lang = tmp_path / "lang"
    write_lang(lang, "ru", "; ru\n[Menu]\nmenu_help=Помощь\n")
    assert main(["check_lang.py", str(lang)]) == 1
    assert "[Info] name" in capsys.readouterr().out


def test_lang_folders_ok(tmp_path):
    lang = tmp_path / "lang"
    write_lang(lang, "ru", "; ru\n[Info]\nname=Русский\n[Menu]\nmenu_help=Помощь\n")
    assert main(["check_lang.py", str(lang)]) == 0


def test_info_section_ignored_by_src(tmp_path):
    lang = tmp_path / "lang"
    write_lang(lang, "ru", "; ru\n[Info]\nname=Русский\n[Menu]\nmenu_help=Помощь\n")
    write_lang(lang, "de", "; de\n[Info]\nname=Deutsch\n[Menu]\nmenu_help=Hilfe\n")
    assert main(["check_lang.py", str(lang), "--src", str(write_code(tmp_path))]) == 0


def test_lang_folders_compared(tmp_path, capsys):
    lang = tmp_path / "lang"
    write_lang(lang, "ru", "; ru\n[Info]\nname=Русский\n[Menu]\nmenu_help=Помощь\n")
    write_lang(lang, "de", "; de\n[Info]\nname=Deutsch\n")
    assert main(["check_lang.py", str(lang)]) == 1
    assert "menu_help" in capsys.readouterr().out
