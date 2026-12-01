"""Pack a release archive.

The game root gets only dinput8.dll (Ultimate ASI Loader) and FableMenu.asi,
the rest goes to FableMenu\\: data/*.csv to FableMenu\\data, every
lang/<code>/ folder to FableMenu\\lang\\<code>, and data/FableMenu.ini as
FableMenu.example.ini. FableMenu.ini itself is not packed: the menu writes it,
and an update must not overwrite the player's settings.

Usage: package.py --asi build/Release/FableMenu.asi --loader dinput8.dll
                  [--out dist/FableMenu-<version>.zip]
Without --out the version is taken from FABLEMENU_VERSION in src/plugin/Menu.h.
"""

import argparse
import re
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def version_from_header(text: str) -> str:
    m = re.search(r'#define\s+FABLEMENU_VERSION\s+"([^"\s]+)', text)
    if not m:
        raise ValueError("FABLEMENU_VERSION not found")
    return m.group(1)


def archive_files(asi: Path, loader: Path, root: Path = ROOT) -> dict[str, Path]:
    files = {
        "dinput8.dll": loader,
        "FableMenu.asi": asi,
        "FableMenu/FableMenu.example.ini": root / "data" / "FableMenu.ini",
    }
    for csv in sorted((root / "data").glob("*.csv")):
        files[f"FableMenu/data/{csv.name}"] = csv
    for folder in sorted(p for p in (root / "lang").iterdir() if p.is_dir()):
        for path in sorted(folder.iterdir()):
            if path.suffix in (".ini", ".csv"):
                files[f"FableMenu/lang/{folder.name}/{path.name}"] = path
    return files


def make_archive(out: Path, files: dict[str, Path]) -> None:
    missing = [str(src) for src in files.values() if not src.is_file()]
    if missing:
        raise FileNotFoundError("missing: " + ", ".join(missing))
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as zf:
        for name, src in files.items():
            zf.write(src, name)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Pack a FableMenu release archive")
    parser.add_argument("--asi", type=Path, required=True)
    parser.add_argument("--loader", type=Path, required=True, help="dinput8.dll from Ultimate ASI Loader")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args(argv)

    out = args.out
    if out is None:
        header = (ROOT / "src" / "plugin" / "Menu.h").read_text(encoding="utf-8", errors="replace")
        out = ROOT / "dist" / f"FableMenu-{version_from_header(header)}.zip"

    make_archive(out, archive_files(args.asi, args.loader))
    print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
