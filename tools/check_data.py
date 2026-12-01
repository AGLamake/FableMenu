"""Check the CSV lists in data/ that the menu loads.

Each row is `id,internal_name,...`: the id must be a unique integer, the name
must not be empty and every row of a file has the same number of columns.

With --src, the rows of lists that index arrays in the code (quests.csv,
weapons.csv) must name the same entry as the array at that index.

Usage: check_data.py [data_dir] [--src src_dir]
Prints errors as `file:line: message`, exits with 1 if there are any.
"""

import csv
import re
import sys
from pathlib import Path

# list -> array in src/plugin/Database.cpp whose index is the row id
CODE_ARRAYS = {
    "quests.csv": "szBuiltInQuests",
    "weapons.csv": "szCreatureWeapons",
}


def check_csv(path: Path) -> list[str]:
    try:
        text = path.read_text(encoding="utf-8-sig")
    except UnicodeDecodeError as e:
        return [f"{path}:1: not UTF-8 ({e.reason} at byte {e.start})"]

    errors = []
    columns = None
    seen = {}
    reader = csv.reader(text.splitlines())
    for row in reader:
        line = reader.line_num
        if not row:
            continue
        where = f"{path}:{line}:"

        if columns is None:
            columns = len(row)
        elif len(row) != columns:
            errors.append(f"{where} {len(row)} columns, expected {columns}")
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

        if len(row) < 2 or not row[1].strip():
            errors.append(f"{where} empty internal name")

    return errors


def read_c_array(source: str, name: str) -> list[str] | None:
    m = re.search(r"\b" + re.escape(name) + r"\s*\[\s*\]\s*=\s*\{(.*?)\};", source, re.S)
    return re.findall(r'"([^"]*)"', m.group(1)) if m else None


def check_against_code(path: Path, names: list[str]) -> list[str]:
    errors = []
    reader = csv.reader(path.read_text(encoding="utf-8-sig").splitlines())
    for row in reader:
        if len(row) < 2:
            continue
        where = f"{path}:{reader.line_num}:"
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
    args = argv[1:]
    src_dir = None
    if "--src" in args:
        i = args.index("--src")
        if i + 1 >= len(args):
            print("--src needs a directory")
            return 1
        src_dir = Path(args[i + 1])
        del args[i:i + 2]
    data_dir = Path(args[0]) if args else Path("data")
    files = sorted(data_dir.glob("*.csv"))
    if not files:
        print(f"{data_dir}: no CSV files")
        return 1

    errors = []
    for path in files:
        errors += check_csv(path)
    if src_dir is not None:
        errors += check_code_lists(data_dir, src_dir)
    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
