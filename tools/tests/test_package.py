import zipfile

import pytest

from package import archive_files, make_archive, version_from_header


def test_layout(tmp_path):
    (tmp_path / "data").mkdir()
    (tmp_path / "lang" / "ru").mkdir(parents=True)
    (tmp_path / "lang" / "de").mkdir()
    (tmp_path / "data" / "FableMenu.ini").write_text("[Settings]\n")
    (tmp_path / "data" / "obj.csv").write_text("1,A,0\n")
    (tmp_path / "data" / "crt.csv").write_text("1,B,0,0\n")
    (tmp_path / "lang" / "ru" / "lang.ini").write_bytes(b"[Info]\nname=x\n")
    (tmp_path / "lang" / "ru" / "obj.csv").write_text("A,a\n")
    (tmp_path / "lang" / "de" / "lang.ini").write_bytes(b"[Info]\nname=y\n")
    asi = tmp_path / "FableMenu.asi"
    loader = tmp_path / "dinput8.dll"
    asi.write_bytes(b"asi")
    loader.write_bytes(b"dll")

    out = tmp_path / "dist" / "FableMenu.zip"
    make_archive(out, archive_files(asi, loader, root=tmp_path))

    with zipfile.ZipFile(out) as zf:
        assert sorted(zf.namelist()) == sorted([
            "dinput8.dll",
            "FableMenu.asi",
            "FableMenu/FableMenu.example.ini",
            "FableMenu/data/crt.csv",
            "FableMenu/data/obj.csv",
            "FableMenu/lang/de/lang.ini",
            "FableMenu/lang/ru/lang.ini",
            "FableMenu/lang/ru/obj.csv",
        ])
        # the settings file itself is made by the menu, so an update keeps the player's settings
        assert "FableMenu/FableMenu.ini" not in zf.namelist()
        assert zf.read("FableMenu/lang/ru/lang.ini") == b"[Info]\nname=x\n"


def test_layout_missing_file(tmp_path):
    with pytest.raises(FileNotFoundError):
        make_archive(tmp_path / "out.zip", {"FableMenu.asi": tmp_path / "nope.asi"})


def test_version_from_header():
    assert version_from_header('#define FABLEMENU_VERSION "0.6.1 (FRC)"') == "0.6.1"


def test_version_missing():
    with pytest.raises(ValueError):
        version_from_header("#define OTHER 1")
