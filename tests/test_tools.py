"""Tests of the tools the workflows depend on (run by tests/run.sh; only the standard library).

What is checked: the release notes and their date, the changelog made from the issues, the plan of CI (which parts a change asks for and
what it does to the releases), the size table and its limits, and that the files generated from
others (the fingerprint table, the default loader.ini) are the ones the tools write now, and that the
test of a board short of memory tells a refusal from a failure (with a board made here).
"""

import base64
import contextlib
import email.message
import fnmatch
import hashlib
import http.server
import io
import json
import re
import subprocess
import sys
import tempfile
import threading
import unittest
import urllib.error
import urllib.parse
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import board_test  # noqa: E402  (tools/ is not a package)
import check_commits  # noqa: E402
import check_sizes  # noqa: E402
import ci_plan  # noqa: E402
import make_changelog  # noqa: E402
import make_db  # noqa: E402
import make_ini  # noqa: E402
import make_page  # noqa: E402
import pack_texts  # noqa: E402
import pages_site  # noqa: E402
import release_notes  # noqa: E402

CHANGELOG = """# Changelog

## [1.2.0] - Unreleased

### Added

- Something new.

## [1.1.0] - 2026-12-11

Less memory.

## 1.0.0 - 2026-12-01

First.
"""

MAP = """
                0x3ffb1000                _loader_net_bss_start = ABSOLUTE (.)
                0x3ffb5000                _loader_net_bss_end = ABSOLUTE (.)
                0x3ffb6000                _bt_bss_start = ABSOLUTE (.)
                0x3ffb6800                _bt_bss_end = ABSOLUTE (.)
                0x3ffb7000                _loaderbt_data_start = ABSOLUTE (.)
                0x3ffb7100                _loaderbt_data_end = ABSOLUTE (.)
"""


class ReleaseNotes(unittest.TestCase):
    """The section of a version in the changelog, and the date of its heading."""

    def test_section(self) -> None:
        """A section ends where the next one starts, with or without brackets in its heading."""
        self.assertEqual(release_notes.section(CHANGELOG, "1.1.0"), "Less memory.")
        self.assertEqual(release_notes.section(CHANGELOG, "1.0.0"), "First.")
        self.assertIn("Something new", release_notes.section(CHANGELOG, "1.2.0"))
        self.assertEqual(release_notes.section(CHANGELOG, "1.3.0"), "")
        self.assertEqual(release_notes.section(CHANGELOG, "1.1"), "")

    def test_date(self) -> None:
        """Unreleased is not a date."""
        self.assertEqual(release_notes.date(CHANGELOG, "1.1.0"), "2026-12-11")
        self.assertEqual(release_notes.date(CHANGELOG, "1.0.0"), "2026-12-01")
        self.assertEqual(release_notes.date(CHANGELOG, "1.2.0"), "")

    def test_this_version(self) -> None:
        """The changelog of the repository has a section for version.txt."""
        version = (ROOT / "version.txt").read_text().strip()
        text = release_notes.CHANGELOG.read_text(encoding="utf-8")
        self.assertTrue(
            release_notes.section(text, version) or release_notes.section(text, version.split("-")[0])
        )


def issue(number: int, kind: str, line: str, impact: str = "Low", **more: str) -> dict:
    """Returns an issue as GitHub gives it, closed and with its line for the changelog."""
    body = f"## Summary\nA fault.\n\n## Changelog\n{line}\n" if line else "## Summary\nA fault.\n"
    field = {"name": impact, "field": {"name": "Impact"}}
    return {
        "number": number,
        "title": f"Issue {number}",
        "url": f"https://example.com/{number}",
        "body": body,
        "state": "CLOSED",
        "stateReason": "COMPLETED",
        "issueType": {"name": kind},
        "issueFieldValues": {"nodes": [{}, field]},
        **more,
    }


class Changelog(unittest.TestCase):
    """The section of a version, made from the issues of its milestone."""

    def test_entry(self) -> None:
        """The first line and its explanation, wherever the part is in the issue."""
        body = "## Changelog\r\nFaster.\r\n\r\nTwice\r\nas much.\r\n\r\n## Related\r\nNothing."
        self.assertEqual(make_changelog.entry(body), ("Faster.", "Twice as much."))
        self.assertEqual(make_changelog.entry("## Summary\nNothing."), ("", ""))

    def test_notes(self) -> None:
        """Groups in their order, most impact first, the link after the line, and equal lines once."""
        issues = [
            issue(1, "Bug", "Small fault."),
            issue(2, "Bug", "Big fault.\nOnly without PSRAM.", "High"),
            issue(3, "Feature", "Something new."),
            issue(4, "Bug", "Small fault."),
            issue(5, "Task", "none"),
            issue(6, "Bug", "Not done.", stateReason="NOT_PLANNED"),
        ]
        self.assertEqual(
            make_changelog.notes(issues),
            "### Features\n\n- Something new ([#3](https://example.com/3)).\n\n"
            "### Fixes\n\n- Big fault ([#2](https://example.com/2)). Only without PSRAM.\n"
            "- Small fault ([#1](https://example.com/1), [#4](https://example.com/4)).",
        )
        self.assertEqual(make_changelog.missing(issues), [])

    def test_missing(self) -> None:
        """What is open, has no line, has it pending or has no type stops the section."""
        issues = [
            issue(1, "Bug", "Fixed.", state="OPEN", stateReason=""),
            issue(2, "Bug", ""),
            issue(3, "Task", "pending: to be decided"),
            {**issue(4, "Bug", "Fixed."), "issueType": None},
            issue(5, "Bug", "", stateReason="DUPLICATE"),
        ]
        self.assertEqual(
            [fault.split()[0] for fault in make_changelog.missing(issues)], ["#1", "#2", "#3", "#4"]
        )

    def test_insert(self) -> None:
        """A new section goes first; one that was there is only replaced when asked for."""
        new = make_changelog.insert(CHANGELOG, "1.3.0", "## [1.3.0] - 2027-01-02\n\nNew.", False)
        self.assertTrue(new.startswith("# Changelog\n\n## [1.3.0] - 2027-01-02\n\nNew.\n\n## [1.2.0]"))
        self.assertEqual(release_notes.date(new, "1.3.0"), "2027-01-02")
        with self.assertRaises(ValueError):
            make_changelog.insert(CHANGELOG, "1.1.0", "## [1.1.0] - 2027-01-02\n\nNew.", False)
        again = make_changelog.insert(CHANGELOG, "1.1.0", "## [1.1.0] - 2027-01-02\n\nNew.", True)
        self.assertEqual(release_notes.section(again, "1.1.0"), "New.")
        self.assertEqual(release_notes.section(again, "1.0.0"), "First.")
        self.assertEqual(again.count("## [1.1.0]"), 1)


class Plan(unittest.TestCase):
    """What a change makes CI do."""

    def test_parts(self) -> None:
        """Each part runs for its files; the workflows run them all; the docs run none.

        The screenshots check the site, whose home page shows them.
        """
        self.assertEqual(
            ci_plan.plan(["README.md", "docs/en/menu.md"]),
            {"firmware": False, "tests": False, "web": False},
        )
        self.assertEqual(
            ci_plan.plan(["docs/images/menu.png"]), {"firmware": False, "tests": False, "web": True}
        )
        self.assertEqual(
            ci_plan.plan(["web/install/app.js"]), {"firmware": False, "tests": False, "web": True}
        )
        self.assertEqual(ci_plan.plan(["main/net/wifi.cpp"]), {"firmware": True, "tests": True, "web": False})
        self.assertEqual(ci_plan.plan(["main/net/page.html"]), {"firmware": True, "tests": True, "web": True})
        self.assertEqual(ci_plan.plan(["tools/make_db.py"]), {"firmware": False, "tests": True, "web": False})
        self.assertEqual(ci_plan.plan(["patches/fabgl-x.patch"])["firmware"], True)
        self.assertEqual(  # its tables are checked with the patches and the tools
            ci_plan.plan(["docs/es/building.md"]), {"firmware": False, "tests": True, "web": False}
        )
        self.assertEqual(set(ci_plan.plan([".github/workflows/ci.yml"]).values()), {True})
        self.assertEqual(set(ci_plan.plan([]).values()), {False})

    def release(self, version: str, before: str, to_main: bool = True, released: bool = False) -> tuple:
        """Runs the release check against the changelog of these tests."""
        with mock.patch.object(release_notes.CHANGELOG.__class__, "read_text", return_value=CHANGELOG):
            return ci_plan.release_check(version, before, to_main, released)

    def test_release(self) -> None:
        """A new version.txt announces a release, and needs its dated section before main."""
        note, errors, warnings = self.release("1.1.0", "1.1.0")
        self.assertIn("No release", note)
        self.assertEqual((errors, warnings), ([], []))

        note, errors, warnings = self.release("1.1.0", "1.0.0")
        self.assertIn("Release v1.1.0", note)
        self.assertEqual((errors, warnings), ([], []))

        _, errors, warnings = self.release("1.2.0", "1.1.0")
        self.assertEqual(len(errors), 1)
        self.assertIn("no date", errors[0])
        _, errors, warnings = self.release("1.2.0", "1.1.0", to_main=False)
        self.assertEqual((len(errors), len(warnings)), (0, 1))

        # a test version takes the section of its base version, dated or not
        _, errors, warnings = self.release("1.2.0-beta1", "1.1.0")
        self.assertEqual((errors, warnings), ([], []))

        _, errors, _ = self.release("1.3.0", "1.1.0")
        self.assertIn("no section", errors[0])
        _, errors, _ = self.release("1.1.0", "1.0.0", released=True)
        self.assertIn("already released", errors[0])
        _, errors, _ = self.release("1.1", "1.0.0")
        self.assertIn("x.y.z", errors[0])


class Commits(unittest.TestCase):
    """The rules of CONTRIBUTING.md for the commits."""

    def test_good(self) -> None:
        """The ones this repository has."""
        for title in (
            "feat(menu): R, S, C and X open the custom ROMs, the slots, the thanks and the diagnosis panel",
            "docs: C64, Classic99 and Amiga 500 in the extra emulators (#21)",
            "chore(release): 1.1.2",
            "feat(config)!: a new name for the key",
        ):
            self.assertEqual(check_commits.problems(title), [], title)
        self.assertEqual(
            check_commits.problems("fix: a\n\nWhy.\n\nCo-Authored-By: Ann <ann@example.org>\n"), []
        )

    def test_titles(self) -> None:
        """A title out of the rules, or a merge commit."""
        for title in ("Release 1.0.9", "Fix: the menu", "feat menu: x", "fix(Menu): x", "feat:x", "wip: x"):
            self.assertEqual(len(check_commits.problems(title)), 1, title)
        self.assertIn("characters", check_commits.problems("fix: " + "a" * 100)[0])
        self.assertIn("full stop", check_commits.problems("fix: the menu.")[0])
        self.assertIn("blank line", check_commits.problems("fix: the menu\nand more")[0])
        self.assertIn("merge", check_commits.problems("Merge branch 'main' into x", parents=2)[0])

    def test_lines_of_assistants(self) -> None:
        """The lines the assistants add."""
        for line in (
            "Co-Authored-By: Claude <noreply@anthropic.com>",
            "Co-authored-by: Copilot <copilot@github.com>",
            "Claude-Session: https://claude.ai/code/session_1",
            "Generated with [Claude Code](https://claude.com/claude-code)",
        ):
            self.assertEqual(len(check_commits.problems(f"fix: the menu\n\n{line}\n")), 1, line)


class Documented(unittest.TestCase):
    """The tables of building.md, in both languages, have every patch and every tool."""

    def tables(self) -> dict[str, str]:
        """The rows of the tables of each building.md."""
        files = {lang: ROOT / "docs" / lang / "building.md" for lang in ("en", "es")}
        return {
            lang: "\n".join(
                line for line in path.read_text(encoding="utf-8").splitlines() if line.startswith("|")
            )
            for lang, path in files.items()
        }

    def test_patches(self) -> None:
        """Every patch is in a row (some share one, with a *), and every row has its patch."""
        patches = [path.name for path in (ROOT / "patches").glob("*.patch")]
        self.assertTrue(patches)
        for lang, rows in self.tables().items():
            named = re.findall(r"`([a-z0-9*-]+\.patch)`", rows)
            for patch in patches:
                self.assertTrue(any(fnmatch.fnmatch(patch, name) for name in named), f"{lang}: {patch}")
            for name in named:
                self.assertTrue(fnmatch.filter(patches, name), f"{lang}: {name} is not in patches/")

    def test_tools(self) -> None:
        """Every script and source of tools/ is named in a row, and every one named is there."""
        listed = subprocess.run(
            ["git", "ls-files", "tools"], cwd=ROOT, capture_output=True, text=True, check=True
        ).stdout.split()
        tools = [name for name in listed if Path(name).suffix in (".py", ".sh", ".js", ".c", ".cpp")]
        self.assertTrue(tools)
        for lang, rows in self.tables().items():
            for name in tools:
                self.assertTrue(
                    re.search(re.escape(name) + r"\b", rows), f"{lang}: {name} is not in the tables"
                )
            for name in re.findall(r"`(tools/[\w.]+\.\w+)", rows):
                self.assertTrue((ROOT / name).exists(), f"{lang}: {name} is not there")


class KnownImages(unittest.TestCase):
    """The list of known images: its header, its revision, and what is published with it."""

    HEAD = "# emu-loader-esp32 firmware.db format 1 revision {}\n# columns\n"
    LINE = "{},espectrum,1.4.15,official,github,release,20260301,db9+rstbutton,ok\n".format("a" * 64)

    def test_header(self) -> None:
        """The first line of the list of the repository says its format and revision."""
        form, revision = make_db.header(make_db.LIST.read_text(encoding="utf-8"))
        self.assertEqual(form, make_db.FORMAT)
        self.assertRegex(str(revision), r"^20\d{8}$")

    def test_next_revision(self) -> None:
        """Today with 01, or the next one of the same day."""
        self.assertEqual(make_db.next_revision(2026121101, "20261212"), 2026121201)
        self.assertEqual(make_db.next_revision(2026121201, "20261212"), 2026121202)
        self.assertEqual(make_db.next_revision(2026121309, "20261212"), 2026121310)

    def test_extra_versions(self) -> None:
        """The versions of the extra emulators, from the names their files have on the card."""
        for emulator, stem, version in (
            ("coco", "CoCo.0.24.0", "0.24.0"),
            ("amiga", "Amiga 500.build-20261105-8c5ad37", "build-20261105-8c5ad37"),
            ("especcy", "ESPeccy.2504261505.nopsram", "2504261505.nopsram"),
            ("classic99", "Classic99-0.2.0-standalone-app", "0.2.0"),
            ("ttgo-vga32-atari800", "TTGO-VGA32-Atari800-v0.3.1-standalone", "0.3.1"),
            ("nes", "NES.#last", "#last"),
            ("markiii", "Mark III.1.0.8", "1.0.8"),
            ("x1", "Sharp X1.1.0.8.rev3", "1.0.8.rev3"),
            ("msx2", "MSX2.1.0.8", "1.0.8"),
            ("espectrum", "firmware-1.4pr2-1.4pr3", "1.4pr3"),
        ):
            self.assertEqual(make_db.version_of_name(stem, emulator), version)

    def test_revision_checked(self) -> None:
        """CI: a list that changed needs a newer revision; the same lines, or a first list, need nothing."""
        old = self.HEAD.format(2026121101) + self.LINE
        self.assertEqual(ci_plan.list_check("", old), [])
        self.assertEqual(ci_plan.list_check(old, old), [])
        self.assertEqual(ci_plan.list_check(old, self.HEAD.format(2026121102) + self.LINE), [])
        changed = self.LINE.replace("db9+", "psram+db9+")
        self.assertEqual(len(ci_plan.list_check(old, self.HEAD.format(2026121101) + changed)), 1)
        self.assertEqual(ci_plan.list_check(old, self.HEAD.format(2026121102) + changed), [])
        self.assertEqual(len(ci_plan.list_check(old, changed)), 1)

    def test_home_page_has_its_screenshots(self) -> None:
        """pages_site.py copies the pages and every screenshot the home page shows."""
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            names = pages_site.copy_pages(out)
            self.assertIn("menu-cards.png", names)
            self.assertEqual(sorted(p.name for p in (out / "images").iterdir()), names)
            self.assertTrue((out / "install" / "index.html").is_file())

    def offered(self, *versions: str) -> list[str]:
        """Returns the versions of versions.json for releases published in that order, oldest first."""
        found = [
            {
                "tagName": f"v{v}",
                "isPrerelease": "-" in v,
                "isDraft": v == "draft",
                "publishedAt": f"2026-12-{day:02}T10:00:00Z",
            }
            for day, v in enumerate(versions, 1)
        ]

        def download(_repo: str, tag: str, name: str, folder: Path) -> Path | None:
            if tag == "v1.0.2":  # a release without its full image
                return None
            folder.mkdir(parents=True, exist_ok=True)
            (folder / name).write_bytes(tag.encode())
            return folder / name

        with (
            tempfile.TemporaryDirectory() as folder,
            mock.patch.object(pages_site, "releases", return_value=found[::-1]),
            mock.patch.object(pages_site, "download", side_effect=download),
            contextlib.redirect_stdout(io.StringIO()),
        ):
            out = Path(folder)
            listed = [v["version"] for v in pages_site.build("owner/repo", out)]
            images = sorted(p.name for p in (out / "firmware").iterdir())
            self.assertEqual(images, sorted(f"v{v}" for v in listed))
            return listed

    def test_versions_of_the_installer(self) -> None:
        """The installer offers the latest three releases, and a test version until its release."""
        self.assertEqual(self.offered("1.0.0", "1.0.1", "1.0.3"), ["1.0.3", "1.0.1", "1.0.0"])
        self.assertEqual(self.offered("1.0.0", "1.0.1", "1.0.2", "1.0.3"), ["1.0.3", "1.0.1", "1.0.0"])
        old = ("1.0.7", "1.0.8", "1.0.9", "1.1.0-beta3", "1.1.0-beta4")
        self.assertEqual(self.offered(*old), ["1.1.0-beta4", "1.0.9", "1.0.8", "1.0.7"])
        self.assertEqual(self.offered(*old, "1.1.0", "draft"), ["1.1.0", "1.0.9", "1.0.8"])

    def test_published(self) -> None:
        """pages_site.py publishes the list with firmware.json: what the loader checks before using it."""
        with tempfile.TemporaryDirectory() as folder:
            info = pages_site.publish_list(Path(folder))
            data = (Path(folder) / "firmware.db").read_bytes()
            self.assertEqual(json.loads((Path(folder) / "firmware.json").read_text()), info)
            self.assertEqual(info["size"], len(data))
            self.assertEqual(info["sha256"], hashlib.sha256(data).hexdigest())
            self.assertEqual(info["lines"], len(make_db.read_list()))
            self.assertEqual(info["revision"], make_db.header(data.decode())[1])


class Sizes(unittest.TestCase):
    """The size table and what stops a build."""

    SIZES = {
        "bin": 1500000,
        "dram": 50000,
        "menu": 34000,
        "no_bt": 24000,
        "iram": 100000,
        "net_given_back": 16000,
    }  # noqa: RUF012
    LIMITS = {"bin": 1600000, "dram": 57000, "iram": 108500, "net_given_back": 15000}  # noqa: RUF012
    APP = check_sizes.apps(Path("build"))[0]

    def test_given_back(self) -> None:
        """The areas of the map file the menu gives to the heap."""
        with mock.patch.object(Path, "read_text", return_value=MAP):
            self.assertEqual(check_sizes.given_back(Path("x.map")), (0x4000, 0x800 + 0x100))

    def test_released_size(self) -> None:
        """The loader of a release is loader-<version>.bin, not the full image or another file."""
        assets = {"loader-full-1.1.0.bin": 4194304, "loader-1.1.0.bin": 1558416, "bootloader.bin": 20000}
        self.assertEqual(check_sizes.released_size(self.APP, assets), 1558416)
        self.assertIsNone(check_sizes.released_size(self.APP, {"loader-debug-1.1.0.zip": 5}))

    def test_limits(self) -> None:
        """Each limit passed is an error; growth since the release, a warning."""
        self.assertEqual(check_sizes.problems(self.APP, self.SIZES, self.LIMITS, "v1", 1499000), ([], []))
        for key in ("bin", "dram", "iram"):
            errors, _ = check_sizes.problems(
                self.APP, {**self.SIZES, key: self.LIMITS[key] + 1}, self.LIMITS, "", None
            )
            self.assertEqual(len(errors), 1, key)
        errors, _ = check_sizes.problems(
            self.APP, {**self.SIZES, "net_given_back": 14999}, self.LIMITS, "", None
        )
        self.assertEqual(len(errors), 1)
        _, warnings = check_sizes.problems(self.APP, self.SIZES, self.LIMITS, "v1", 1400000)
        self.assertEqual(len(warnings), 1)

    def test_table(self) -> None:
        """One row for each size, with what changed since main and since the release."""
        rows = check_sizes.table(self.SIZES, self.LIMITS, {"bin": 1499000, "dram": 50000}, "v1.1.0", 1500100)
        self.assertEqual(len(rows), 7)
        self.assertEqual(rows[2], "| binary | 1,500,000 | 1,600,000 (94 %) | +1,000 | -100 |")
        self.assertEqual(rows[3], "| static RAM | 50,000 | 57,000 (88 %) | = | - |")
        self.assertIn("| - | - | - |", check_sizes.table(self.SIZES, None, {}, "", None)[6])

    def test_budget(self) -> None:
        """The limits of the repository are the ones the check reads."""
        budget = json.loads(check_sizes.BUDGET.read_text())
        self.assertEqual(set(self.LIMITS), set(budget["loader"]))


class Generated(unittest.TestCase):
    """Files written by a tool from another file are the ones the tool writes now."""

    def unchanged(self, target: Path, build: object) -> None:
        """Runs a tool that writes `target` and checks it wrote what was there."""
        before = target.read_bytes()
        try:
            with mock.patch("builtins.print"):
                build()
            self.assertEqual(target.read_bytes(), before, f"{target.name} is not up to date: run its tool")
        finally:
            target.write_bytes(before)

    def test_fingerprints(self) -> None:
        """main/card/firmware_db.inc comes from tools/firmware.db (tools/make_db.py)."""
        self.unchanged(make_db.INC, make_db.build)

    def test_fingerprint_lines(self) -> None:
        """Every image of the list says what it needs and its layout, and no file is there twice."""
        entries = make_db.read_list()
        self.assertGreater(len(entries), 100)
        self.assertEqual(len({e.c_line().split("}")[0] for e in entries}), len(entries))

    def test_loader_ini(self) -> None:
        """main/card/loader_ini.inc comes from tools/loader.ini.example (tools/make_ini.py)."""
        # its text, not its bytes: another zlib may compress it in another way
        size, text = make_ini.packed(make_ini.TARGET.read_text(encoding="utf-8"))
        self.assertEqual(text, make_ini.source(), "loader_ini.inc is not up to date: run tools/make_ini.py")
        self.assertEqual(size, len(text))

    def test_packed_texts(self) -> None:
        """The packed texts come from the tables of texts (tools/pack_texts.py), and expand to them."""
        for path, text in pack_texts.build().items():
            self.assertEqual(
                path.read_text(encoding="utf-8"),
                text,
                f"{path.name} is not up to date: run tools/pack_texts.py",
            )
        texts = [b"abcabcabc abc", b"", b"caf\xc3\xa9 abc abc"]
        pairs, packed = pack_texts.pack(texts * 2)
        self.assertTrue(pairs)
        self.assertLess(sum(map(len, packed)), sum(map(len, texts)) * 2)
        self.assertEqual([pack_texts.expand(t, pairs) for t in packed], texts * 2)
        # a byte of a pair is one no text has
        self.assertFalse(set(pairs) & {c for t in texts for c in t})

    def test_page(self) -> None:
        """The page loses its indentation and comments, nothing else, and texts of several lines stop it."""
        page = "<p>\n  a // b\n</p>\n\n<script>\n  // note\n  let a = `x`; // y\n  /* z */\n</script>\n"
        self.assertEqual(
            make_page.smaller(page), "<p>\na // b\n</p>\n<script>\nlet a = `x`; // y\n</script>\n"
        )
        for text in ("let a = `x", "<pre>", "<textarea id=a>"):
            with self.assertRaises(SystemExit):
                make_page.smaller(text)

    def test_page_minified(self) -> None:
        """Without Node the page goes only without its indentation, and a failure of the minifier stops the build."""
        page = "<p>\n  a\n</p>\n"
        with mock.patch.object(make_page.shutil, "which", return_value=None):
            self.assertEqual(make_page.minified(page), make_page.smaller(page))
        with (
            mock.patch.object(make_page.shutil, "which", return_value="node"),
            mock.patch.object(make_page, "PACKAGES", ()),
            mock.patch.object(make_page.subprocess, "run") as run,
        ):
            run.return_value.returncode, run.return_value.stdout = 0, b"<p>a"
            self.assertEqual(make_page.minified(page), "<p>a")
            run.return_value.returncode, run.return_value.stdout = 1, b""
            with self.assertRaises(SystemExit):
                make_page.minified(page)


class FakeBoard(http.server.BaseHTTPRequestHandler):
    """The part of the web API that board_test.py edges uses. crash: KB free under which it restarts."""

    crash = 0
    corrupt = 0
    boot = 1
    free = 60
    file = b""

    def log_message(self, *_: object) -> None:
        """Nothing on the screen."""

    def answer(self, data: object, status: int = 200) -> None:
        """Sends JSON, or bytes as they are."""
        body = data if isinstance(data, bytes) else json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", "text/plain" if isinstance(data, bytes) else "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self) -> None:
        """Memory, settings, the page and the file."""
        board = type(self)
        url = urllib.parse.urlsplit(self.path)
        asked = dict(urllib.parse.parse_qsl(url.query))
        if url.path == "/api/memtest":
            kb = board.free * 1024
            self.answer(
                {
                    "boot": board.boot,
                    "reset": 4,
                    "free": kb,
                    "largest": kb,
                    "lowest": kb,
                    "psram": 0,
                    "held": 0,
                }
            )
            if "clear" in asked:
                board.free = 60
            elif "free" in asked:
                board.free = int(asked["free"])
        elif url.path == "/api/settings":
            self.answer({"ftp": 0})
        elif asked.get("op") == "get":
            self.answer(
                board.file[:-1] + bytes([board.file[-1] ^ 1]) if board.free <= board.corrupt else board.file
            )
        else:
            self.answer({"version": "1", "board": "fake", "psram": 0})

    def do_POST(self) -> None:
        """The card. Short of memory it refuses, or restarts."""
        board = type(self)
        data = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        if board.free <= board.crash:
            board.boot += 1
            board.free = 60
            self.close_connection = True
            return
        if self.path == "/api/memtest/https":
            self.answer({"error": "memory" if board.free <= 20 else ""})
            return
        if "op=upload" in self.path:
            if board.free <= 10 and not board.corrupt:
                self.answer({"error": "memory"}, 500)
                return
            board.file = data
        self.answer({})


class BoardEdges(unittest.TestCase):
    """board_test.py edges against a board that refuses, restarts or gives other bytes."""

    def run_edges(self, *options: str, **board: int) -> tuple[int, str]:
        """Returns the exit code and the output."""
        handler = type("Board", (FakeBoard,), board)
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        output = io.StringIO()
        arguments = [
            "board_test.py",
            "edges",
            "--host",
            f"127.0.0.1:{server.server_port}",
            "--settle",
            "0.01",
            *options,
        ]
        with (
            mock.patch.object(sys, "argv", arguments),
            contextlib.redirect_stdout(output),
            self.assertRaises(SystemExit) as end,
        ):
            board_test.main()
        server.shutdown()
        server.server_close()
        return end.exception.code, output.getvalue()

    def test_refuses(self) -> None:
        """Refusing what does not fit is right."""
        code, output = self.run_edges()
        self.assertEqual(code, 0, output)
        self.assertIn("ok   free 6 KB", output)
        self.assertIn("card refused (500 memory)", output)

    def test_https(self) -> None:
        """The request to GitHub is asked for only with --https."""
        code, output = self.run_edges("--https")
        self.assertEqual(code, 0, output)
        self.assertIn("https ok", output)
        self.assertIn("https refused (memory)", output)

    def test_restarts(self) -> None:
        """A restart fails, and lower levels are not tried."""
        code, output = self.run_edges(crash=15)
        self.assertEqual(code, 1, output)
        self.assertIn("ok   free 20 KB", output)
        self.assertIn("FAIL free 15 KB: RESTARTED", output)
        self.assertNotIn("free 10 KB", output)

    def test_other_bytes(self) -> None:
        """A file that comes back different fails."""
        code, output = self.run_edges(corrupt=20)
        self.assertEqual(code, 1, output)
        self.assertIn("FAIL free 20 KB", output)
        self.assertIn("OTHER BYTES", output)


DOWNLOADED = b"image" * 20000


def fake_github_file(offer: dict) -> bytes:
    """The file of a version, or none for the one that GitHub keeps with another name."""
    if offer["asset"] == "gone.bin":
        raise urllib.error.HTTPError("", 404, "", email.message.Message(), None)
    return DOWNLOADED


class FakeModes(http.server.BaseHTTPRequestHandler):
    """The part of the web API that board_test.py modes uses. broken: the mode whose downloads fail."""

    INI = b"[loader]\r\nvideo=vga400_60\r\n; video=auto\r\nwifi_ssid=net\r\n"
    ini = INI
    mode = ""  # the one it started in
    seen: list[str] = []  # noqa: RUF012 (each test starts its own)
    broken = ""
    away = 0  # requests not answered yet, while it restarts
    searching = 0
    other_bytes = False  # what is read back is not what was sent
    offers = (
        {"id": 0, "target": "loader", "state": "new", "web": False, "sha256": True, "asset": "loader-9.bin"},
        {"id": 1, "target": "espectrum", "state": "on_card", "web": False, "sha256": True, "asset": "a.bin"},
        {"id": 2, "target": "cpcesp", "state": "new", "web": True, "sha256": False, "asset": "b.bin"},
        {"id": 3, "target": "espectrum", "state": "new", "web": False, "sha256": True, "asset": "gone.bin"},
        {"id": 4, "target": "espectrum", "state": "new", "web": False, "sha256": True, "asset": "c.bin"},
    )
    card: set[str] = set()  # noqa: RUF012 (each test starts its own)
    asked: list[str] = []  # noqa: RUF012 (each test starts its own)

    log_message = FakeBoard.log_message
    answer = FakeBoard.answer

    def restarting(self) -> bool:
        """While it restarts it does not answer."""
        board = type(self)
        if not board.away:
            return False
        board.away -= 1
        self.close_connection = True
        return True

    def do_GET(self) -> None:
        """What the modes read."""
        board = type(self)
        if self.restarting():
            return
        url = urllib.parse.urlsplit(self.path)
        if url.path == "/api/sd":
            self.answer(board.ini)
        elif url.path == "/api/settings":
            self.answer({"crt": int(board.mode.startswith("crt"))})
        elif url.path == "/api/stats":
            self.answer({"ram": 50000, "ramLargest": 30000, "ramMin": 9000})
        elif url.path == "/api/github/scan":
            board.searching -= 1
            self.found()
        elif url.path == "/api/download":
            path = dict(urllib.parse.parse_qsl(url.query))["path"]
            self.answer(b"other" if board.other_bytes else DOWNLOADED, 200 if path in board.card else 404)
        else:
            self.answer({"version": "1.2.0", "board": "fake", "psram": 0, "loaded": "espectrum/x"})

    def found(self) -> None:
        """How the search goes."""
        running = type(self).searching > 0
        self.answer(
            {
                "running": running,
                "partial": False,
                "offers": [] if running else [{"tag": "v1", "repo": "x/y", **o} for o in type(self).offers],
                "errors": [],
                "steps": [{"what": "loader"}],
            }
        )

    def do_POST(self) -> None:
        """loader.ini written, the restart, a download and a search."""
        board = type(self)
        data = self.rfile.read(int(self.headers.get("Content-Length") or 0))
        if self.path.startswith("/api/sd?"):
            board.ini = data
        elif self.path.startswith("/api/boot?"):
            board.mode = re.search(rb"(?m)^video=(\w+)", board.ini)[1].decode()
            board.seen.append(board.mode)
            board.away = 2
            board.searching = 3
        elif self.path.startswith("/api/github/get?"):
            asked = dict(urllib.parse.parse_qsl(urllib.parse.urlsplit(self.path).query))
            board.asked.append(asked["asset"])
            if board.mode == board.broken or board.searching > 0:  # the search of its start
                self.answer({"error": "download"}, 500)
                return
            board.card.add("espectrum/" + asked["asset"])
            self.answer({"done": "saved"})
            return
        elif self.path.startswith("/api/delete?"):
            board.card.discard(dict(urllib.parse.parse_qsl(urllib.parse.urlsplit(self.path).query))["path"])
        elif self.path.startswith("/api/github/scan"):
            board.searching = 2
            self.found()
            return
        self.answer({})


class BoardModes(unittest.TestCase):
    """board_test.py modes, against a board made here."""

    def run_modes(self, *options: str, **state: object) -> tuple[int, str, type[FakeModes]]:
        """Runs it on a new board; returns its exit code, what it prints and the board."""
        board = type("Board", (FakeModes,), {"seen": [], "card": set(), "asked": [], **state})
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), board)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        output = io.StringIO()
        arguments = [
            "board_test.py",
            "modes",
            "--host",
            f"127.0.0.1:{server.server_port}",
            "--poll",
            "0.01",
            *options,
        ]
        with (
            mock.patch.object(sys, "argv", arguments),
            mock.patch.object(board_test, "questions_left", return_value=(60, 0)),
            mock.patch.object(board_test, "github_file", fake_github_file),
            contextlib.redirect_stdout(output),
            self.assertRaises(SystemExit) as end,
        ):
            board_test.main()
        server.shutdown()
        server.server_close()
        return end.exception.code, output.getvalue(), board

    def test_names(self) -> None:
        """The modes are the ones of the loader."""
        source = (ROOT / "main" / "screen" / "video.cpp").read_text(encoding="utf-8")
        table = source[source.index("VIDEO_INFO[VIDEO_COUNT]") : source.index("VIDEO_SIGNAL[VIDEO_COUNT]")]
        self.assertEqual(re.findall(r'\{ "(\w+)", "', table), list(board_test.VIDEO_MODES))

    def test_every_mode(self) -> None:
        """It starts the board in each one, and leaves loader.ini as it was."""
        code, output, board = self.run_modes()
        self.assertEqual(code, 0, output)
        self.assertEqual(board.seen, [*board_test.VIDEO_MODES, "vga400_60"])
        self.assertEqual(board.ini, FakeModes.INI)
        self.assertIn("without PSRAM", output)
        self.assertRegex(output, r"\| crt768 \| ok \| \d+ \| ok \| 5 \| 50,000 \| 30,000 \| 9,000 \| ok \|")
        self.assertEqual(set(board.asked), {"c.bin"})  # neither the loader nor one on the card
        self.assertEqual(board.card, set())  # nor is it left there

    def test_other_bytes(self) -> None:
        """A download that is read back different fails."""
        code, output, board = self.run_modes("--only", "crt384", other_bytes=True)
        self.assertEqual(code, 1, output)
        self.assertIn("| crt384 | OTHER BYTES |", output)
        self.assertEqual(board.card, set())

    def test_nothing_to_download(self) -> None:
        """With every version on the card, it says so."""
        code, output, _ = self.run_modes("--only", "crt384", offers=FakeModes.offers[:3])
        self.assertEqual(code, 1, output)
        self.assertIn("| crt384 | no version to download", output)

    def test_failure(self) -> None:
        """A mode that fails is told, the next one is tried and loader.ini is put back."""
        code, output, board = self.run_modes("--only", "crt384,crt768", broken="crt384")
        self.assertEqual(code, 1, output)
        self.assertIn("| crt384 | download | 0 | ok | 5 |", output)
        self.assertIn("9,000 | **FAIL** |", output)
        self.assertEqual(board.seen, ["crt384", "crt768", "vga400_60"])
        self.assertEqual(board.ini, FakeModes.INI)

    def test_settings(self) -> None:
        """Only the line of the setting changes, with the ends of line it has."""
        ini = b"; video=x\r\n video = auto\r\nvideo_sync=1\r\n"
        self.assertEqual(
            board_test.with_setting(ini, "video", "crt768"),
            b"; video=x\r\n video =crt768\r\nvideo_sync=1\r\n",
        )
        self.assertEqual(board_test.with_setting(b"a=1\n", "video", "auto"), b"a=1\nvideo=auto\n")

    def test_without_extras(self) -> None:
        """The extra emulators are commented out, and nothing else changes."""
        self.assertEqual(
            board_test.without_extras(
                b"video=auto\r\n; extra_emulator1=x\r\nextra_emulator2=nes | NES\r\nlog=1\r\n"
            ),
            b"video=auto\r\n; extra_emulator1=x\r\n;extra_emulator2=nes | NES\r\nlog=1\r\n",
        )


class Sources(unittest.TestCase):
    """main/sources.txt, the list of files of the build and of the PC tests."""

    def test_list(self) -> None:
        """Every source file is there, once, and those that say they are tested on the PC are."""
        lines = (ROOT / "main/sources.txt").read_text().splitlines()
        rows = [line.split() for line in lines if not line.startswith("#")]
        names = [row[0] for row in rows]
        there = {p.relative_to(ROOT / "main").as_posix() for p in (ROOT / "main").rglob("*.c*")}
        there = {name for name in there if name.endswith((".c", ".cpp"))}
        self.assertEqual(sorted(names), sorted(there))
        self.assertTrue(all(set(row[1:]) <= {"pc", "ftp"} for row in rows))
        for row in rows:
            header = (ROOT / "main" / row[0]).with_suffix(".h")
            if header.exists() and "tested on the PC" in header.read_text().replace("\n// ", " "):
                self.assertTrue(row[1:], row[0] + " says it is tested on the PC")


class FakeSerial:
    """A serial port that answers what is written to it with `answer`, a few bytes a read."""

    def __init__(self, answer: bytes) -> None:
        self.answer = answer
        self.written = b""

    def write(self, data: bytes) -> None:
        """Keeps what the tool sends."""
        self.written += data

    def read(self, _size: int) -> bytes:
        """Returns the next bytes of the answer."""
        part, self.answer = self.answer[:7], self.answer[7:]
        return part


class BoardSerial(unittest.TestCase):
    """board_test.py serial: the answer of a command among the lines of the log."""

    def test_answer(self) -> None:
        """The lines of the answer and its end, also when the board says error or nothing."""
        port = FakeSerial(
            b"loader: menu\r\n@emu: version=1.2.0\r\nloader: @emu ok not this\r\n@emu: loaded=a/b\r\n"
            b"@emu ok\r\n@emu: late\r\n"
        )
        lines, end = board_test.serial_command(port, ["info"], 1)
        self.assertEqual((lines, end), (["version=1.2.0", "loaded=a/b"], "ok"))
        self.assertEqual(port.written, b"\n@emu info\n")
        port = FakeSerial(b"@emu error missing\n")
        self.assertEqual(
            board_test.serial_command(port, ["boot", "msx/x", "my preset"], 1), ([], "error missing")
        )
        self.assertEqual(port.written, b"\n@emu boot msx/x my preset\n")
        self.assertEqual(
            board_test.serial_command(FakeSerial(b"@emu: half\n@emu o"), ["info"], 0.05), (["half"], "")
        )

    def test_file(self) -> None:
        """The file of `get` comes back whole, and a damaged one is refused."""
        data = bytes(range(256)) * 3
        lines = [f"size={len(data)}"] + [
            base64.b64encode(data[at : at + 57]).decode() for at in range(0, len(data), 57)
        ]
        self.assertEqual(board_test.serial_file(lines), data)
        self.assertEqual(board_test.serial_file(["size=0"]), b"")
        for damaged in ([], ["Zg=="], ["size=2", "Zg=="], ["size=1", "Z!=="], [lines[0], *lines[2:]]):
            with self.assertRaises(ValueError):
                board_test.serial_file(damaged)


if __name__ == "__main__":
    unittest.main()
