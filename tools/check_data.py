"""Check the CSV lists in data/ that the menu loads.

Each row is `id,internal_name,...`: the id must be a unique integer, the name
must not be empty and every row of a file has the same number of columns.

Usage: check_data.py [data_dir]
Prints errors as `file:line: message`, exits with 1 if there are any.
"""

import csv
import sys
from pathlib import Path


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


def main(argv: list[str]) -> int:
    data_dir = Path(argv[1]) if len(argv) > 1 else Path("data")
    files = sorted(data_dir.glob("*.csv"))
    if not files:
        print(f"{data_dir}: no CSV files")
        return 1

    errors = []
    for path in files:
        errors += check_csv(path)
    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
