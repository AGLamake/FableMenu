"""Check the CSV lists the menu loads.

data/<list>.csv holds what is shared by all languages:
`id,internal_name[,crash[,limited]]`. The id is a unique integer, the name is
not empty, every row of a file has the same number of columns and the flags
are empty, 0 or 1.

With --lang, every lang/<code>/<list>.csv holds one language's text:
`internal_name,translation[,note]`. Its list must exist in data/, each name
must be one of that list's names and appear once, the translation must not be
empty.

With --src, the rows of lists that index arrays in the code (quests.csv,
weapons.csv) must name the same entry as the array at that index.

Usage: check_data.py [data_dir] [--lang lang_dir] [--src src_dir]
Prints errors as `file:line: message`, exits with 1 if there are any.
"""

import argparse
import csv
import re
import sys
from pathlib import Path

# list -> array in src/plugin/Database.cpp whose index is the row id
CODE_ARRAYS = {
    "quests.csv": "szBuiltInQuests",
    "weapons.csv": "szCreatureWeapons",
}

FLAGS = {"", "0", "1"}


def read_rows(path: Path):
    """(line, row) for each non-empty row, or raises UnicodeDecodeError."""
    reader = csv.reader(path.read_text(encoding="utf-8-sig").splitlines())
    for row in reader:
        if row:
            yield reader.line_num, row


def not_utf8(path: Path, e: UnicodeDecodeError) -> list[str]:
    return [f"{path}:1: not UTF-8 ({e.reason} at byte {e.start})"]


def check_data_csv(path: Path) -> list[str]:
    errors = []
    columns = None
    seen = {}
    try:
        rows = list(read_rows(path))
    except UnicodeDecodeError as e:
        return not_utf8(path, e)

    for line, row in rows:
        where = f"{path}:{line}:"
        if columns is None:
            columns = len(row)
        if len(row) != columns:
            errors.append(f"{where} {len(row)} columns, expected {columns}")
            continue
        if not 2 <= len(row) <= 4:
            errors.append(f"{where} {len(row)} columns, expected id,name[,crash[,limited]]")
            continue

        try:
            row_id = int(row[0])
        except ValueError:
            errors.append(f"{where} id is not an integer: {row[0]!r}")
        else:
            if row_id in seen:
                errors.append(f"{where} duplicate id {row_id} (first on line {seen[row_id]})")
            else:
                seen[row_id] = line

        if not row[1].strip():
            errors.append(f"{where} empty internal name")
        for flag in row[2:]:
            if flag not in FLAGS:
                errors.append(f"{where} flag must be empty, 0 or 1: {flag!r}")
    return errors


def data_names(path: Path) -> set[str]:
    try:
        return {row[1] for _, row in read_rows(path) if len(row) > 1}
    except UnicodeDecodeError:
        return set()


def check_lang_csv(path: Path, known: set[str]) -> list[str]:
    errors = []
    seen = {}
    try:
        rows = list(read_rows(path))
    except UnicodeDecodeError as e:
        return not_utf8(path, e)

    for line, row in rows:
        where = f"{path}:{line}:"
        if not 2 <= len(row) <= 3:
            errors.append(f"{where} {len(row)} columns, expected name,translation[,note]")
            continue
        name = row[0]
        if name not in known:
            errors.append(f"{where} {name!r} is not in the data list")
        if name in seen:
            errors.append(f"{where} duplicate {name!r} (first on line {seen[name]})")
        else:
            seen[name] = line
        if not row[1].strip():
            errors.append(f"{where} empty translation for {name!r}")
    return errors


def check_lang_dirs(data_dir: Path, lang_dir: Path) -> list[str]:
    errors = []
    for folder in sorted(p for p in lang_dir.iterdir() if p.is_dir()):
        for path in sorted(folder.glob("*.csv")):
            data = data_dir / path.name
            if not data.exists():
                errors.append(f"{path}:1: no {data}")
                continue
            errors += check_lang_csv(path, data_names(data))
    return errors


def read_c_array(source: str, name: str) -> list[str] | None:
    m = re.search(r"\b" + re.escape(name) + r"\s*\[\s*\]\s*=\s*\{(.*?)\};", source, re.S)
    return re.findall(r'"([^"]*)"', m.group(1)) if m else None


def check_against_code(path: Path, names: list[str]) -> list[str]:
    errors = []
    for line, row in read_rows(path):
        if len(row) < 2:
            continue
        where = f"{path}:{line}:"
        try:
            index = int(row[0])
        except ValueError:
            continue
        if not 0 <= index < len(names):
            errors.append(f"{where} id {index} is outside the array (size {len(names)})")
        elif names[index] != row[1]:
            errors.append(f"{where} id {index} is {names[index]!r} in code, not {row[1]!r}")
    return errors


def check_code_lists(data_dir: Path, src_dir: Path) -> list[str]:
    source = "\n".join(p.read_text(encoding="utf-8", errors="replace")
                       for p in sorted(src_dir.rglob("*.cpp")))
    errors = []
    for filename, array in CODE_ARRAYS.items():
        path = data_dir / filename
        if not path.exists():
            continue
        names = read_c_array(source, array)
        if names is None:
            errors.append(f"{path}:1: array {array} not found in {src_dir}")
        else:
            errors += check_against_code(path, names)
    return errors


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Check the menu's CSV lists")
    parser.add_argument("data_dir", nargs="?", type=Path, default=Path("data"))
    parser.add_argument("--lang", type=Path, help="check the translated lists in lang/<code>/")
    parser.add_argument("--src", type=Path, help="check lists that index arrays in the code")
    args = parser.parse_args(argv[1:])

    files = sorted(args.data_dir.glob("*.csv"))
    if not files:
        print(f"{args.data_dir}: no CSV files")
        return 1

    errors = []
    for path in files:
        errors += check_data_csv(path)
    if args.lang is not None:
        errors += check_lang_dirs(args.data_dir, args.lang)
    if args.src is not None:
        errors += check_code_lists(args.data_dir, args.src)
    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
