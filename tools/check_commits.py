#!/usr/bin/env python3
"""Checks the commits of a change against CONTRIBUTING.md: the job Commits of CI, or by hand before a push.

  - the title is a Conventional Commit: type(scope): what it does, 100 characters at most, no full stop
  - no merge commits: a branch is put on top of main with a rebase
  - no lines added by assistants (Co-Authored-By, session links, "Generated with")

Usage: check_commits.py [RANGE]     a range of git, by default origin/main..HEAD
Exits with 1 if a commit does not follow them, and says what is wrong with each one.
"""

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TYPES = ("feat", "fix", "perf", "refactor", "docs", "test", "build", "ci", "style", "chore", "revert")
MAX_TITLE = 100
TITLE = re.compile(rf"(?:{'|'.join(TYPES)})(?:\([a-z0-9][a-z0-9.-]*\))?!?: \S.*")
ASSISTANTS = r"(?:claude|anthropic|copilot|chatgpt|openai|codex|gemini|cursor)"
ADDED_LINES = (
    re.compile(rf"^\s*co-authored-by:.*\b{ASSISTANTS}", re.IGNORECASE),
    re.compile(r"^\s*claude-session\b", re.IGNORECASE),
    re.compile(rf"\bgenerated (?:with|by)\b.*\b{ASSISTANTS}", re.IGNORECASE),
    re.compile(r"https://claude\.ai/"),
)


def problems(message: str, parents: int = 1) -> list[str]:
    """Returns what is wrong with a commit, from its message and how many parents it has."""
    title, *rest = message.strip().split("\n")
    found = []
    if parents > 1:
        found.append("a merge commit: rebase the branch on main instead")
    elif not TITLE.fullmatch(title):
        found.append(f"the title is not type(scope): text, with one of these types: {', '.join(TYPES)}")
    if len(title) > MAX_TITLE:
        found.append(f"the title has {len(title)} characters, and {MAX_TITLE} is the most")
    if title.endswith("."):
        found.append("the title ends with a full stop")
    if rest and rest[0].strip():
        found.append("there is no blank line after the title")
    found += [
        f"a line added by an assistant: {line.strip()}"
        for line in rest
        if any(p.search(line) for p in ADDED_LINES)
    ]
    return found


def commits(span: str) -> list[tuple[str, int, str]]:
    """Returns the commits of a range, oldest first: its short id, how many parents it has and its message."""
    log = subprocess.run(
        ["git", "log", "--reverse", "-z", "--format=%h%n%p%n%B", span, "--"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        check=True,
    ).stdout
    found = []
    for entry in filter(None, log.split("\0")):
        commit, parents, message = entry.split("\n", 2)
        found.append((commit, len(parents.split()), message))
    return found


def main() -> None:
    """Checks the range given on the command line."""
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("range", nargs="?", default="origin/main..HEAD", help="default: origin/main..HEAD")
    span = parser.parse_args().range
    failed = False
    for commit, parents, message in commits(span):
        wrong = problems(message, parents)
        print(f"{'FAIL' if wrong else 'ok  '} {commit} {message.splitlines()[0] if message.strip() else ''}")
        for problem in wrong:
            print(f"       {problem}")
        failed = failed or bool(wrong)
    if failed:
        print("\nCONTRIBUTING.md says how the commits are written. To change them: git rebase -i origin/main")
        sys.exit(1)


if __name__ == "__main__":
    main()
