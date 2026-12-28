#!/usr/bin/env python3
"""Builds the site of GitHub Pages: the home page and the web installer.

The site is web/ (the home page, and the installer in install/), the screenshots of docs/images that
the home page shows, in images/, and the full image (loader-full-<version>.bin) of the latest three
releases and of a test version newer than them, with their list in versions.json (version, tag,
prerelease, date, file, size, SHA-256): the browser cannot download the files of the releases
themselves, GitHub does not allow it from other sites. Uses the GitHub CLI (gh) with GH_TOKEN.

It also holds the list of known images, tools/firmware.db, and firmware.json, which tells the WiFi
mode of the loader its format, revision, lines, size and SHA-256: the loader gets the list when its
revision is newer than its own (main/net/updates.cpp).

Usage: pages_site.py --repo OWNER/REPO [--out _site]
"""

import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path

WEB = Path(__file__).resolve().parent.parent / "web"
IMAGES = Path(__file__).resolve().parent.parent / "docs" / "images"
LIST = Path(__file__).resolve().parent / "firmware.db"
MAX_RELEASES = 100  # asked of GitHub
OFFERED = 3  # releases the installer offers


def releases(repo: str) -> list[dict]:
    """Returns the releases of the repository, newest first, as gh lists them."""
    fields = "tagName,isPrerelease,isDraft,publishedAt"
    command = ["gh", "release", "list", "-R", repo, "-L", str(MAX_RELEASES), "--json", fields]
    return json.loads(subprocess.run(command, capture_output=True, text=True, check=True).stdout)


def download(repo: str, tag: str, name: str, folder: Path) -> Path | None:
    """Downloads an asset of a release into `folder`; None if the release does not have it."""
    folder.mkdir(parents=True, exist_ok=True)
    command = ["gh", "release", "download", tag, "-R", repo, "-p", name, "-D", str(folder), "--clobber"]
    if subprocess.run(command, check=False).returncode:
        return None
    return folder / name


def offered(published: list[dict]) -> list[dict]:
    """Returns the releases the installer may offer, newest first: no drafts, no outdated test versions.

    Of the test versions, only the latest one, and only until a release follows it.
    """
    newest = sorted(
        (r for r in published if not r["isDraft"]), key=lambda r: r["publishedAt"] or "", reverse=True
    )
    stable = [r for r in newest if not r["isPrerelease"]]
    return [r for r in newest[:1] if r["isPrerelease"]] + stable


def publish_list(out: Path) -> dict:
    """Copies the list of known images to `out` with firmware.json, which describes it; returns that."""
    data = LIST.read_bytes()
    match = re.match(rb"# emu-loader-esp32 firmware\.db format (\d+) revision (\d+)\n", data)
    if not match:
        raise SystemExit(f"{LIST}: no header")
    lines = [line for line in data.decode("utf-8").splitlines()[1:] if line and not line.startswith("#")]
    info = {
        "format": int(match.group(1)),
        "revision": int(match.group(2)),
        "lines": len(lines),
        "size": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
    }
    out.mkdir(parents=True, exist_ok=True)
    (out / "firmware.db").write_bytes(data)
    (out / "firmware.json").write_text(json.dumps(info))
    return info


def copy_pages(out: Path) -> list[str]:
    """Copies web/ to `out` with the screenshots its home page shows; returns their names."""
    shutil.copytree(WEB, out, dirs_exist_ok=True)
    names = sorted(set(re.findall(r'"images/([\w-]+\.png)"', (WEB / "index.html").read_text("utf-8"))))
    (out / "images").mkdir(exist_ok=True)
    for name in names:
        shutil.copyfile(IMAGES / name, out / "images" / name)
    return names


def build(repo: str, out: Path) -> list[dict]:
    """Copies the pages to `out`, adds the full image of the releases offered and returns their list."""
    copy_pages(out)
    versions = []
    for release in offered(releases(repo)):
        if sum(not v["prerelease"] for v in versions) == OFFERED:
            break
        tag = release["tagName"]
        version = tag.removeprefix("v")
        name = f"loader-full-{version}.bin"
        file = download(repo, tag, name, out / "firmware" / tag)
        if file is None:
            print(f"{tag}: no {name}, left out")
            continue
        data = file.read_bytes()
        versions.append(
            {
                "version": version,
                "tag": tag,
                "prerelease": release["isPrerelease"],
                "date": (release["publishedAt"] or "")[:10],
                "file": f"firmware/{tag}/{name}",
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
            }
        )
        print(f"{tag}: {name}, {len(data)} bytes")
    (out / "versions.json").write_text(json.dumps(versions, indent=1))
    info = publish_list(out)
    print(f"firmware.db: revision {info['revision']}, {info['lines']} lines")
    return versions


def main() -> None:
    """Builds the site for the repository given on the command line."""
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--repo", required=True, help="OWNER/REPO of the releases")
    parser.add_argument("--out", default="_site", help="folder of the site (default: _site)")
    args = parser.parse_args()
    build(args.repo, Path(args.out))


if __name__ == "__main__":
    main()
