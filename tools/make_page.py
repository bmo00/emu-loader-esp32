"""Makes the page of the WiFi mode as it goes in the loader: smaller, then compressed (gzip).

Compressed with Zopfli where its Python package is installed (pip install zopfli): the same gzip format,
2.5 KB smaller; with zlib otherwise, and it says so. The builds that are published have it (build.yml).

Out go the indentation, the empty lines and the lines that are only a comment. The lines themselves stay
as they are, so the page works the same and an error of the browser still shows readable code. The
text between the marks of a template or of a <pre> or <textarea> of several lines would change: there
is none in the page, and this stops if one appears.

Usage: make_page.py page.html page.html.gz   (main/CMakeLists.txt; tools/web_preview.js tests its result)
"""

from __future__ import annotations

import gzip
import re
import sys
from pathlib import Path


def smaller(text: str) -> str:
    """Returns the page without what only helps to read its source."""
    lines = []
    script = False
    for number, raw in enumerate(text.split("\n"), 1):
        line = raw.strip()
        if line.startswith("<script"):
            script = True
        elif line.startswith("</script"):
            script = False
        if script and line.startswith("//"):
            continue
        if re.fullmatch(r"/\*(?:(?!\*/).)*\*/|<!--(?:(?!-->).)*-->", line):
            continue
        if line.count("`") % 2 or re.search(r"<(pre|textarea)\b(?!.*</\1>)", line):
            sys.exit(f"page.html:{number}: text of several lines, whose spaces would be lost")
        if line:
            lines.append(line)
    return "\n".join(lines) + "\n"


def compressed(data: bytes) -> bytes:
    """Returns the data as a gzip file, the smallest this computer can make."""
    try:
        import zopfli.gzip  # noqa: PLC0415  (optional)
    except ImportError:
        print(
            "make_page.py: no zopfli package, the page goes 2.5 KB bigger (pip install zopfli)",
            file=sys.stderr,
        )
        return gzip.compress(data, 9, mtime=0)
    return zopfli.gzip.compress(data, numiterations=15)


def main() -> None:
    """Writes the page compressed; without a target, as text on the standard output."""
    text = smaller(Path(sys.argv[1]).read_text(encoding="utf-8"))
    if len(sys.argv) > 2:
        Path(sys.argv[2]).write_bytes(compressed(text.encode()))
    else:
        sys.stdout.buffer.write(text.encode())


if __name__ == "__main__":
    main()
