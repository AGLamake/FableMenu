"""Check the UI translation files in lang/.

Every file must parse: UTF-8 (BOM allowed), `;` comments, no repeated key
within a section. With more than one file, each is compared to the first one
(sorted by name): missing and extra keys, different printf placeholders.

Usage: check_lang.py [lang_dir]
Exits with 1 if anything is wrong.
"""

import re
import sys
from pathlib import Path

PLACEHOLDER = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?[diouxXeEfFgGcsp]")


def parse_ini(path: Path) -> dict[str, dict[str, str]]:
    sections: dict[str, dict[str, str]] = {}
    section = None
    text = path.read_text(encoding="utf-8-sig")
    for line_no, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith(";"):
            continue
        if line.startswith("[") and line.endswith("]"):
            section = sections.setdefault(line[1:-1].strip(), {})
            continue
        if "=" not in line:
            raise ValueError(f"{path}:{line_no}: expected key=value: {line!r}")
        if section is None:
            raise ValueError(f"{path}:{line_no}: key outside of a section: {line!r}")
        key, value = line.split("=", 1)
        key = key.strip()
        if key in section:
            raise ValueError(f"{path}:{line_no}: duplicate key {key!r}")
        section[key] = value.strip()
    return sections


def placeholders(text: str) -> list[str]:
    return PLACEHOLDER.findall(text.replace("%%", ""))


def compare_langs(base: dict, other: dict) -> list[str]:
    errors = []
    for name in base.keys() | other.keys():
        base_keys = base.get(name, {})
        other_keys = other.get(name, {})
        for key in sorted(base_keys.keys() - other_keys.keys()):
            errors.append(f"[{name}] {key}: missing")
        for key in sorted(other_keys.keys() - base_keys.keys()):
            errors.append(f"[{name}] {key}: extra key")
        for key in sorted(base_keys.keys() & other_keys.keys()):
            want = placeholders(base_keys[key])
            got = placeholders(other_keys[key])
            if want != got:
                errors.append(f"[{name}] {key}: placeholders {got}, expected {want}")
    return sorted(errors)


def check_bom_section(path: Path) -> list[str]:
    # GetPrivateProfileString keeps the BOM as part of line 1, so a section
    # header there is never found by the game
    first_line = path.read_bytes().split(b"\n", 1)[0]
    if first_line.startswith(b"\xef\xbb\xbf["):
        return [f"{path}:1: section header right after BOM is not found by the game, put a comment line first"]
    return []


def main(argv: list[str]) -> int:
    lang_dir = Path(argv[1]) if len(argv) > 1 else Path("lang")
    files = sorted(lang_dir.glob("*.ini"))
    if not files:
        print(f"{lang_dir}: no .ini files")
        return 1

    parsed = {}
    errors = []
    for path in files:
        errors += check_bom_section(path)
        try:
            parsed[path] = parse_ini(path)
        except (ValueError, UnicodeDecodeError) as e:
            errors.append(str(e) if isinstance(e, ValueError) else f"{path}: not UTF-8 ({e.reason})")

    if len(parsed) > 1 and files[0] in parsed:
        base = parsed[files[0]]
        for path, lang in parsed.items():
            if path != files[0]:
                errors += [f"{path}: {e}" for e in compare_langs(base, lang)]

    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
