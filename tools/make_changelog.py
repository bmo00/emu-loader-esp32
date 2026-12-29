#!/usr/bin/env python3
"""Writes the section of a version of CHANGELOG.md from the closed issues of its milestone.

Usage: make_changelog.py VERSION [--write [--replace]] [--draft] [--date YYYY-MM-DD]

  VERSION     the milestone, and the version of the section (1.2.0)
  --write     puts the section in CHANGELOG.md; without it, it is only printed
  --replace   with --write, takes the place of a section of that version that is already there
  --draft     goes on with issues still open, or without their line, and says which ones
  --date      the date of the heading, today by default

Each issue has a part "## Changelog". Its first line is what the users read, and the link to the issue goes
after it; the lines that follow, if any, explain it. "none" leaves the issue out, and "pending" means that it is
not written yet. Issues with the same line are told once. Features go first, then changes (tasks) and fixes
(bugs), each with the ones of most impact first. What was closed as not planned or as a duplicate is left out.

It needs the GitHub CLI (gh) with a session. Exits with 1, and writes nothing, if an issue is open or has no line.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import textwrap
from datetime import date

import release_notes

REPO = "bmo00/emu-loader-esp32"
WIDTH = 118
GROUPS = {"Feature": "Features", "Task": "Changes", "Bug": "Fixes"}  # in the order they are written
IMPACTS = ("High", "Medium", "Low")
QUERY = """
query($owner: String!, $name: String!, $title: String!) {
  repository(owner: $owner, name: $name) {
    milestones(first: 20, query: $title) {
      nodes {
        title
        issues(first: 100) {
          pageInfo { hasNextPage }
          nodes {
            number title url body state stateReason
            issueType { name }
            issueFieldValues(first: 25) {
              nodes {
                ... on IssueFieldSingleSelectValue { name field { ... on IssueFieldSingleSelect { name } } }
              }
            }
          }
        }
      }
    }
  }
}
"""


def milestone(repo: str, version: str) -> list[dict]:
    """Returns the issues of the milestone of a version, as GitHub gives them."""
    owner, name = repo.split("/")
    fields = {"query": QUERY, "owner": owner, "name": name, "title": version}
    command = ["gh", "api", "graphql"]
    for key, value in fields.items():
        command += ["-f", f"{key}={value}"]
    run = subprocess.run(command, capture_output=True, text=True, check=False)
    if run.returncode:
        sys.exit(f"GitHub did not answer: {run.stderr.strip()}")
    found = json.loads(run.stdout)["data"]["repository"]["milestones"]["nodes"]
    issues = next((m["issues"] for m in found if m["title"] == version), None)
    if issues is None:
        sys.exit(f"there is no milestone {version} in {repo}")
    if issues["pageInfo"]["hasNextPage"]:
        sys.exit(f"the milestone {version} has more than 100 issues, and only 100 are read")
    return issues["nodes"]


def entry(body: str) -> tuple[str, str]:
    """Returns the line of an issue for the users and its explanation, from the text of the issue."""
    match = re.search(r"^## Changelog[ \t]*\n(.*?)(?=^## |\Z)", body.replace("\r\n", "\n"), re.M | re.S)
    line, _, rest = match.group(1).strip().partition("\n") if match else ("", "", "")
    return line.strip(), " ".join(rest.split())


def impact(issue: dict) -> int:
    """Returns the place of an issue by its field Impact: 0 is the highest; without one, the last."""
    for value in issue["issueFieldValues"]["nodes"]:
        if value.get("field", {}).get("name") == "Impact" and value["name"] in IMPACTS:
            return IMPACTS.index(value["name"])
    return len(IMPACTS)


def is_none(line: str) -> bool:
    """Tells if an issue says that it is not for the changelog."""
    return line.lower().rstrip(".") == "none"


def discarded(issue: dict) -> bool:
    """Tells if an issue was closed without doing it."""
    return issue["state"] == "CLOSED" and issue["stateReason"] in ("NOT_PLANNED", "DUPLICATE")


def missing(issues: list[dict]) -> list[str]:
    """Returns what is left to do before the section can be written, one line for each fault."""
    found = []
    for issue in sorted(issues, key=lambda i: i["number"]):
        if discarded(issue):
            continue
        name = f"#{issue['number']} {issue['title']}"
        line = entry(issue["body"])[0]
        if issue["state"] == "OPEN":
            found.append(f"{name}: it is open")
        if not line:
            found.append(f'{name}: it has no part "## Changelog"')
        elif line.lower().startswith("pending"):
            found.append(f"{name}: its line for the changelog is pending")
        elif not is_none(line) and (issue["issueType"] or {}).get("name") not in GROUPS:
            found.append(f"{name}: its type is none of {', '.join(GROUPS)}")
    return found


def notes(issues: list[dict]) -> str:
    """Returns the text of the section, without its heading."""
    groups: dict[str, dict[str, tuple[str, list[str]]]] = {group: {} for group in GROUPS}
    for issue in sorted(issues, key=lambda i: (impact(i), i["number"])):
        line, more = entry(issue["body"])
        kind = (issue["issueType"] or {}).get("name")
        if discarded(issue) or not line or is_none(line) or line.lower().startswith("pending"):
            continue
        if kind in GROUPS:
            links = groups[kind].setdefault(line.rstrip("."), (more, []))[1]
            links.append(f"[#{issue['number']}]({issue['url']})")
    parts = []
    for kind, lines in groups.items():
        if lines:
            items = [
                textwrap.fill(
                    f"{line} ({', '.join(links)}).{' ' * bool(more)}{more}",
                    WIDTH,
                    initial_indent="- ",
                    subsequent_indent="  ",
                    break_long_words=False,
                    break_on_hyphens=False,
                )
                for line, (more, links) in lines.items()
            ]
            parts.append(f"### {GROUPS[kind]}\n\n" + "\n".join(items))
    return "\n\n".join(parts)


def insert(text: str, version: str, section: str, replace: bool) -> str:
    """Returns a changelog with a section put before the others, or in the place of the one it had."""
    old = re.search(r"^## \[?" + re.escape(version) + r"\]?(?![\w.-]).*?(?=^## |\Z)", text, re.M | re.S)
    if old and not replace:
        raise ValueError(f"CHANGELOG.md already has a section for {version}: --replace writes it again")
    first = old or re.search(r"^## ", text, re.M)
    start, end = (first.start(), old.end() if old else first.start()) if first else (len(text), len(text))
    return (text[:start].rstrip() + f"\n\n{section}\n\n" + text[end:]).rstrip() + "\n"


def main() -> None:
    """Prints or writes the section of the version given on the command line."""
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("version", help="version, such as 1.2.0: the title of its milestone")
    parser.add_argument("--write", action="store_true", help="write the section in CHANGELOG.md")
    parser.add_argument("--replace", action="store_true", help="with --write, replace the section there is")
    parser.add_argument("--draft", action="store_true", help="go on with issues open or without their line")
    parser.add_argument("--date", type=date.fromisoformat, default=date.today(), help="YYYY-MM-DD")
    parser.add_argument("--repo", default=REPO, help=f"owner/repo ({REPO} by default)")
    args = parser.parse_args()
    issues = milestone(args.repo, args.version)
    faults = missing(issues)
    if faults:
        print("\n".join(faults), file=sys.stderr)
        if not args.draft:
            sys.exit(f"the changelog of {args.version} cannot be written yet: {len(faults)} things to do")
    body = notes(issues)
    if not body:
        sys.exit(f"no issue of the milestone {args.version} has a line for the changelog")
    section = f"## [{args.version}] - {args.date}\n\n{body}"
    if not args.write:
        print(section)
        return
    text = release_notes.CHANGELOG.read_text(encoding="utf-8")
    try:
        text = insert(text, args.version, section, args.replace)
    except ValueError as error:
        sys.exit(str(error))
    release_notes.CHANGELOG.write_text(text, encoding="utf-8")
    print(f"CHANGELOG.md: section {args.version} written. Read it before the pull request of the version")


if __name__ == "__main__":
    main()
