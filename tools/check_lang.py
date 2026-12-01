"""Check the UI translation files lang/<code>/lang.ini.

Every file must parse: UTF-8 (BOM allowed), `;` comments, no repeated key
within a section, and have `[Info] name=` (the language name in the menu).
With more than one language, each is compared to lang/ru (or the first one):
missing and extra keys, different printf placeholders. [Info] is left out of
all comparisons.

With --src, every file is also compared to the keys the code reads through
GetLang().ReadString(section, key, default): keys missing from the file, keys
the code never reads, placeholders that differ from the English default.

Usage: check_lang.py [lang_dir] [--src src_dir]
Exits with 1 if anything is wrong.
"""

import argparse
import re
import sys
from pathlib import Path

LANG_FILE = "lang.ini"
BASE_LANG = "ru"
INFO = "Info"
PLACEHOLDER = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?[diouxXeEfFgGcsp]")
LITERAL = r'"(?:[^"\\\n]|\\.)*"'
READ_STRING = re.compile(
    r"GetLang\(\)\s*\.ReadString\(\s*(" + LITERAL + r")\s*,\s*(" + LITERAL + r")\s*(\w+\s*)?,\s*((?:(?:" + LITERAL + r"|\w+)\s*)+)\)"
)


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


def unquote(literals: str) -> str:
    # joins adjacent C string literals, only the escapes used in menu strings
    parts = re.findall(LITERAL, literals)
    text = "".join(p[1:-1] for p in parts)
    return text.replace('\\"', '"').replace("\\n", "\n").replace("\\\\", "\\")


def code_keys(src_dir: Path) -> tuple[dict[tuple[str, str], str], list[str]]:
    """(section, key) -> English default for every ReadString call, plus errors."""
    keys = {}
    errors = []
    for path in sorted(src_dir.rglob("*.cpp")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for m in READ_STRING.finditer(text):
            line = text.count("\n", 0, m.start()) + 1
            section, key = unquote(m.group(1)), unquote(m.group(2))
            if m.group(3):
                errors.append(f"{path}:{line}: key {key!r} is glued to {m.group(3).strip()}, it is never found")
                continue
            keys.setdefault((section, key), unquote(m.group(4)))
    return keys, errors


def compare_code(code: dict[tuple[str, str], str], lang: dict) -> list[str]:
    errors = []
    in_file = {(section, key) for section, keys in lang.items() for key in keys}
    for section, key in sorted(code.keys() - in_file):
        errors.append(f"[{section}] {key}: missing")
    for section, key in sorted(in_file - code.keys()):
        errors.append(f"[{section}] {key}: not used in code")
    for section, key in sorted(code.keys() & in_file):
        want = placeholders(code[(section, key)])
        got = placeholders(lang[section][key])
        if want != got:
            errors.append(f"[{section}] {key}: placeholders {got}, expected {want}")
    return errors


def check_bom_section(path: Path) -> list[str]:
    # GetPrivateProfileString keeps the BOM as part of line 1, so a section
    # header there is never found by the game
    first_line = path.read_bytes().split(b"\n", 1)[0]
    if first_line.startswith(b"\xef\xbb\xbf["):
        return [f"{path}:1: section header right after BOM is not found by the game, put a comment line first"]
    return []


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Check UI translation files")
    parser.add_argument("lang_dir", nargs="?", type=Path, default=Path("lang"))
    parser.add_argument("--src", type=Path, help="compare with the keys read by the code")
    args = parser.parse_args(argv[1:])
    lang_dir = args.lang_dir
    files = sorted(lang_dir.glob(f"*/{LANG_FILE}"))
    if not files:
        print(f"{lang_dir}: no */{LANG_FILE} files")
        return 1

    parsed = {}
    errors = []
    for path in files:
        errors += check_bom_section(path)
        try:
            sections = parse_ini(path)
        except (ValueError, UnicodeDecodeError) as e:
            errors.append(str(e) if isinstance(e, ValueError) else f"{path}: not UTF-8 ({e.reason})")
            continue
        info = sections.pop(INFO, {})
        if not info.get("name"):
            errors.append(f"{path}: [{INFO}] name is missing (the language name shown in the menu)")
        parsed[path] = sections

    # Russian is the most complete translation, the others are compared to it
    base_path = lang_dir / BASE_LANG / LANG_FILE
    if base_path not in parsed and parsed:
        base_path = next(iter(parsed))
    if len(parsed) > 1:
        for path, lang in parsed.items():
            if path != base_path:
                errors += [f"{path}: {e}" for e in compare_langs(parsed[base_path], lang)]

    if args.src:
        code, code_errors = code_keys(args.src)
        errors += code_errors
        for path, lang in parsed.items():
            errors += [f"{path}: {e}" for e in compare_code(code, lang)]

    for error in errors:
        print(error)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
