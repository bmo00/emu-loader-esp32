"""Makes the page of the WiFi mode as it goes in the loader: minified, then compressed (gzip).

Two optional parts, and without one of them the page works the same but is bigger, and this says so. The
builds that are published have both (build.yml):

- tools/minify_page.js minifies it, where Node and its packages are (npm install --prefix tools): 4.7 KB
  less. Without it, out go only the indentation, the empty lines and the lines that are only a comment.
  The text between the marks of a template or of a <pre> or <textarea> of several lines would change
  then: there is none in the page, and this stops if one appears.
- Zopfli compresses it, where its Python package is (pip install zopfli): the same gzip format, 2.5 KB
  smaller than with zlib.

Usage: make_page.py page.html page.html.gz   (main/CMakeLists.txt; tools/web_preview.js tests its result)
"""

from __future__ import annotations

import gzip
import re
import shutil
import subprocess
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
PACKAGES = ("html-minifier", "lightningcss", "terser")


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


def minified(text: str) -> str:
    """Returns the page minified, or only without what helps to read it where that cannot be done."""
    node = shutil.which("node")
    if not node or not all((TOOLS / "node_modules" / name).is_dir() for name in PACKAGES):
        print(
            "make_page.py: no Node or no packages, the page goes 4.7 KB bigger (npm install --prefix tools)",
            file=sys.stderr,
        )
        return smaller(text)
    done = subprocess.run(
        [node, TOOLS / "minify_page.js"], check=False, input=text.encode(), stdout=subprocess.PIPE
    )
    if done.returncode or not done.stdout:
        sys.exit("make_page.py: the page could not be minified")
    return done.stdout.decode()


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
    text = minified(Path(sys.argv[1]).read_text(encoding="utf-8"))
    if len(sys.argv) > 2:
        Path(sys.argv[2]).write_bytes(compressed(text.encode()))
    else:
        sys.stdout.buffer.write(text.encode())


if __name__ == "__main__":
    main()
