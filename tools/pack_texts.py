"""Makes the packed texts of the firmware from its text tables.

The texts of the five languages are written in main/common/i18n.cpp and main/net/net_i18n.cpp. The
firmware does not hold them as they are: the most common pairs of bytes become one byte, a pair may hold
other pairs, and the loader expands each text when it is asked for (textIn, i18n.cpp). The bytes that
stand for a pair are the ones no text uses.

It writes main/common/i18n_packed.inc (the pairs and the texts of the menu) and
main/net/net_i18n_packed.inc (the texts of the WiFi mode).

Usage: pack_texts.py   (from anywhere; the PC tests check that the files are up to date)
"""

from __future__ import annotations

import re
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LANGS = 5
# (texts, their enum, the file made, the name of its arrays)
TABLES = (
    ("main/common/i18n.cpp", "main/common/i18n.h", "Str", "main/common/i18n_packed.inc", "TEXT"),
    ("main/net/net_i18n.cpp", "main/net/net_i18n.h", "NStr", "main/net/net_i18n_packed.inc", "NTEXT"),
)
MIN_USES = 4  # a pair used less does not pay for its two bytes and its step
PER_LINE = 24
ESCAPES = {"n": 10, "t": 9, "\\": 92, '"': 34, "'": 39, "0": 0}


def literal(text: str, at: int) -> tuple[bytes, int]:
    """Reads the C string that starts at text[at] (its quote). Returns its bytes and where it ends."""
    out = bytearray()
    at += 1
    while text[at] != '"':
        if text[at] == "\\":
            if text[at + 1] not in ESCAPES:
                raise ValueError(f"escape not known: \\{text[at + 1]}")
            out.append(ESCAPES[text[at + 1]])
            at += 2
        else:
            out += text[at].encode()
            at += 1
    return bytes(out), at + 1


def read_texts(path: Path) -> list[list[bytes]]:
    """Returns the texts of a table, in its order: for each one, its five languages."""
    text = path.read_text(encoding="utf-8")
    start = text.index("{", text.index("STRINGS["))
    body = text[start + 1 : text.index("\n};", start)]
    rows: list[list[bytes]] = []
    at = 0
    while (at := body.find("T(", at)) >= 0:
        at += 2
        row: list[bytes] = []
        piece = b""
        while body[at] != ")":
            if body[at] == '"':
                more, at = literal(body, at)
                piece += more
                continue
            if body[at] == ",":
                row.append(piece)
                piece = b""
            elif not body[at].isspace():
                raise ValueError(f"{path.name}: not a text: {body[at : at + 20]!r}")
            at += 1
        row.append(piece)
        if len(row) != LANGS:
            raise ValueError(f"{path.name}: {len(row)} languages in {row[0]!r}")
        if any(0 in t for t in row):
            raise ValueError(f"{path.name}: a text with a 0 in it: {row[0]!r}")
        rows.append(row)
    return rows


def count_of(header: Path, enum: str) -> int:
    """Returns how many texts the enum of a table names."""
    text = header.read_text(encoding="utf-8")
    body = re.search(rf"enum {enum} \{{(.*?)\b\w+_COUNT\b", text, re.S)
    if not body:
        raise ValueError(f"{header.name}: enum {enum} not found")
    return len(re.findall(r"\b[A-Z]+_\w+", re.sub(r"//.*", "", body[1])))


def replaced(text: list[int], a: int, b: int, code: int) -> list[int]:
    """Returns the text with every a, b as code."""
    out: list[int] = []
    at = 0
    while at < len(text):
        if at + 1 < len(text) and text[at] == a and text[at + 1] == b:
            out.append(code)
            at += 2
        else:
            out.append(text[at])
            at += 1
    return out


def pack(texts: list[bytes]) -> tuple[dict[int, tuple[int, int]], list[bytes]]:
    """Returns the pairs chosen (the byte of each and its two bytes) and the texts written with them."""
    used = {c for t in texts for c in t}
    free = [c for c in range(1, 256) if c not in used]
    work = [list(t) for t in texts]
    pairs: dict[int, tuple[int, int]] = {}
    for code in free:
        uses: Counter[tuple[int, int]] = Counter()
        for t in work:
            uses.update(zip(t, t[1:], strict=False))
        if not uses:
            break
        # the most used; of those, the lowest bytes, so that the result is always the same
        (a, b), n = min(uses.items(), key=lambda item: (-item[1], item[0]))
        if n < MIN_USES:
            break
        pairs[code] = (a, b)
        work = [replaced(t, a, b, code) for t in work]
    return pairs, [bytes(t) for t in work]


def expand(text: bytes, pairs: dict[int, tuple[int, int]]) -> bytes:
    """Returns a packed text as it was, the way the firmware does it."""
    out = bytearray()
    stack = list(reversed(text))
    while stack:
        c = stack.pop()
        if c in pairs:
            stack += [pairs[c][1], pairs[c][0]]
        else:
            out.append(c)
    return bytes(out)


def depth(code: int, pairs: dict[int, tuple[int, int]]) -> int:
    """Returns how many bytes wait at most while a byte is expanded."""
    if code not in pairs:
        return 0
    a, b = pairs[code]
    return max(1 + depth(a, pairs), depth(b, pairs))


def array(kind: str, name: str, values: list[int]) -> str:
    """Returns a C array with the values."""
    rows = [",".join(str(v) for v in values[i : i + PER_LINE]) for i in range(0, len(values), PER_LINE)]
    return f"static const {kind} {name}[] = {{\n" + ",\n".join(rows) + "\n};\n"


def build() -> dict[Path, str]:
    """Returns the files to write and their text."""
    tables = [read_texts(ROOT / t[0]) for t in TABLES]
    for rows, table in zip(tables, TABLES, strict=True):
        if len(rows) != count_of(ROOT / table[1], table[2]):
            raise ValueError(f"{table[0]}: {len(rows)} texts, and {table[2]} names another number")
    plain = [t for rows in tables for row in rows for t in row]
    pairs, packed = pack(plain)
    for before, after in zip(plain, packed, strict=True):
        if expand(after, pairs) != before:
            raise ValueError(f"a text does not come back: {before!r}")
    files: dict[Path, str] = {}
    at = 0
    for rows, (source, _, _, target, name) in zip(tables, TABLES, strict=True):
        head = f"// Generated by tools/pack_texts.py from {source}. Do not edit.\n"
        if name == "TEXT":
            flat = [b for code in range(256) for b in pairs.get(code, (0, 0))]
            head += (
                f"static constexpr int TEXT_LONGEST = {max(len(t) for t in plain)};\n"
                f"static constexpr int TEXT_DEPTH = {max(depth(c, pairs) for c in pairs)};\n"
                "// the two bytes each byte stands for, 0 for the ones that are themselves\n"
                + array("uint8_t", "TEXT_PAIRS", flat)
            )
        data: list[int] = []
        starts: list[int] = []
        for _ in rows:
            starts.append(len(data))
            for _ in range(LANGS):
                data += list(packed[at]) + [0]
                at += 1
        if len(data) > 0xFFFF:
            raise ValueError(f"{source}: the texts do not fit in 64 KB")
        head += array("uint16_t", f"{name}_AT", starts) + array("uint8_t", f"{name}_PACKED", data)
        files[ROOT / target] = head
    return files


def main() -> None:
    """Writes the packed texts."""
    for path, text in build().items():
        path.write_text(text, encoding="utf-8")
        print(f"{path.relative_to(ROOT)}: {len(text)} characters")


if __name__ == "__main__":
    main()
