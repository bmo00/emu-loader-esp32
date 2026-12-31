# Releases

[README](../../README.md) · [Contributing](../../CONTRIBUTING.md) · [Lifecycle](lifecycle.md) · [Building](building.md) · [Español](../es/releases.md)

For whoever prepares and publishes a version. How each change is made is in [Contributing](../../CONTRIBUTING.md), and its phases before the version in
[Lifecycle of a change](lifecycle.md).

## The way of a version

```mermaid
flowchart TB
  plan["Choose the issues<br/>of the milestone"] --> branch["A branch from main<br/>for each issue"]
  branch --> board["Try it on the boards<br/>results in the issue"]
  board -- "something fails" --> branch
  board --> pr["Pull request to main<br/>CI, Rebase and merge"]
  pr -- "issues still open" --> branch
  pr -- "milestone closed" --> rel["Pull request of the version<br/>release/x.y.z"]
  rel -- "merged" --> pub["Release, tag<br/>and web installer"]
  pub --> inst["Install what was published<br/>on the boards"]
```

An issue can still be added while the version is not published. The boards are tried again in what it touches, and the
number is looked at again.

## Its number
The biggest change of the milestone decides it, from the type of its issues:

```mermaid
flowchart TB
  q1{"Does it break settings<br/>or cards in use?"} -- "yes" --> major["Major<br/>1.2.0 to 2.0.0"]
  q1 -- "no" --> q2{"Is there a Feature?"}
  q2 -- "yes" --> minor["Minor<br/>1.1.4 to 1.2.0"]
  q2 -- "no, only Bug and Task" --> patch["Patch<br/>1.1.3 to 1.1.4"]
```

Versions are only published from `main`, so new features wait in their branches while a patch is being prepared.

## Before preparing it
- Every issue of the milestone is closed: `gh issue list --milestone x.y.z --state open` shows none. What is not going to
  be ready is moved to another milestone.
- The build is tried on real boards in every video mode, because each one leaves another amount of memory (1.1.1
  failed only in VGA without PSRAM), on a board with PSRAM and on one without:

      tools/board_test.py modes --host <address> --save modes.md

  It gives every signal, one after another: switch a 15 kHz television off first, as the VGA modes are not for it.

## The pull request of the version
Its merge publishes the version. It goes from a branch `release/x.y.z` and has:

1. The number in `version.txt`.
2. The section of [`CHANGELOG.md`](../../CHANGELOG.md) with its date, made from the issues of the milestone:

       tools/make_changelog.py 1.2.0 --write

   Each issue has a part *Changelog* with the line the users read (`none` leaves it out). The script groups them by the
   type of the issue, links each one and stops if an issue is open or has no line. Read the result before the
   pull request.
3. In its description, the two tables of `tools/board_test.py modes`, with every mode *ok*. CI has no board and cannot
   check it.

Its own issue, *Release x.y.z*, stays out of the milestone, which has to be closed before. CI says that merging
publishes, and fails if the section or its date is missing or the version is already released. Wait for the whole of CI
before merging: its compiler is not the one of every PC.

## What is published
`.github/workflows/release.yml` does it when the change of `version.txt` reaches `main`.

- The tag is `v<version>` and the description is the section of the changelog (`tools/release_notes.py`).
- The tests and the build run at once, without the compiler cache; only the last job can write to the repository, and
  it publishes with the GitHub CLI.
- The files come from `tools/package_release.sh`, which can also be run by hand after a build: the images,
  `SHA256SUMS` and `debug-<version>.zip` (the ELF and the map file, to decode the addresses of a fault in
  `loader.log`).
- After a release (not a draft) the web installer is published again (`tools/pages_site.py`).

Then the version is installed on the boards as a user would do it, and the milestone is closed.

## By hand
Actions -> Release -> Run workflow, from a branch, tag or commit:

- Test versions: `1.2.0-beta1` is published as a prerelease, with the section of 1.2.0.
- Drafts.
- A release built again, with the `replace` option (`tools/remove_release.py`).

The optional `version` input names the run and must match `version.txt`. If the release fails after the merge, the
correction goes in another pull request, and the release is run by hand from `main`.
