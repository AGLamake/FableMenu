import zipfile

import pytest

from package import archive_files, make_archive, version_from_header


def test_layout(tmp_path):
    (tmp_path / "data").mkdir()
    (tmp_path / "lang").mkdir()
    (tmp_path / "data" / "FableMenu.ini").write_text("[Settings]\n")
    (tmp_path / "data" / "obj.csv").write_text("1,A,a\n")
    (tmp_path / "data" / "crt.csv").write_text("1,B,b\n")
    (tmp_path / "lang" / "ru.ini").write_bytes(b"[Menu]\n")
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
            "FableMenu.ini",
            "fablemenu_lang.ini",
            "crt.csv",
            "obj.csv",
        ])
        assert zf.read("fablemenu_lang.ini") == b"[Menu]\n"


def test_layout_missing_file(tmp_path):
    with pytest.raises(FileNotFoundError):
        make_archive(tmp_path / "out.zip", {"FableMenu.asi": tmp_path / "nope.asi"})


def test_version_from_header():
    assert version_from_header('#define FABLEMENU_VERSION "0.6.1 (FRC)"') == "0.6.1"


def test_version_missing():
    with pytest.raises(ValueError):
        version_from_header("#define OTHER 1")
