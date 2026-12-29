# Contributing

Faults and ideas go to the [issues](https://github.com/bmo00/emu-loader-esp32/issues), in English or
Spanish. For a fault of the loader, say its version, the board and the video mode, and add `loader.log`:
the form asks for them.

To change the code or the docs, start with [Building](docs/en/building.md): how to build, the tests and the
code style.

## From an issue to a version
Faults, new features, docs, tools and CI all go the same way:

1. **Issue.** Nothing is changed without one. It says what is wrong or missing, and when it is done.
2. **Milestone.** The issues of a version are chosen before work starts. One can still be added until the version is
   published: the boards are tried again in what it touches, and the number of the version changes if it has to.
3. **Branch**, from `main`, for one issue or a few of the same subject.
4. **Boards.** The change is tried on them before it is merged, and the results go in the issue. Without a board, say
   so in the pull request.
5. **Pull request** to `main`, with `Closes #<issue>`.
6. **Version.** With every issue of the milestone closed, a pull request of its own publishes it: see [Releases](docs/en/releases.md).

## Version numbers
The biggest change of the milestone decides:

| Part | Goes up with | Example |
|---|---|---|
| Patch | faults corrected, speed or size, tasks and docs | 1.1.3 to 1.1.4 |
| Minor | a new feature | 1.1.4 to 1.2.0 |
| Major | something that breaks the settings or the cards in use | 1.2.0 to 2.0.0 |

Versions are only published from `main`, so new features wait in their branches while a patch is being prepared.

## Branches
From the latest `main`, one for each subject, with a name that says what it does and not the number of a version:

| Branch | For |
|---|---|
| `feature/<name>` | something new, or a change of how it works |
| `fix/<name>` | a fault |
| `docs/<name>` | the docs alone |
| `release/<x.y.z>` | the version being prepared: `version.txt` and its section of `CHANGELOG.md` |

## Commits
In English, as [Conventional Commits](https://www.conventionalcommits.org/): `type(scope): what it does`.

    feat(menu): show the whole name of the selected version
    fix(net): search and download versions on boards without PSRAM

- Types: `feat`, `fix`, `perf`, `refactor`, `docs`, `test`, `build`, `ci`, `style`, `chore` and `revert`.
  The scope is optional: the part of the loader (`menu`, `web`, `wifi`, `slots`...).
- The title says what the change does, in the imperative, in 100 characters at most and with no full stop. The
  reasons, if they are needed, go after a blank line.
- One subject for each commit, with its tests, its docs in English and Spanish. If users notice it, its line for
  them goes in the part *Changelog* of its issue, and from there to `CHANGELOG.md`. Every commit builds.
- No lines added by assistants: `Co-Authored-By`, session links or "Generated with".

## Before a push

    tools/check_format.sh       # the format of the code
    tests/run.sh                # the tests on the PC
    tools/check_commits.py      # the commits of the branch

CI runs the three of them again.

## Pull requests
- Everything reaches `main` through a pull request, with the check *CI* passed.
- Each one is about one subject and goes to `main`, not to the branch of another. If it needs the code of another, it
  waits until that one is merged.
- They are merged with **Rebase and merge**, the only way the repository allows: each commit stays in `main` as
  it was written. Fix the commits of the branch (`git rebase -i origin/main`) instead of adding others that correct them.
- What changes the screen, the memory or the network has to work in every video mode, with and without PSRAM.
- The pull request of a version is the release, and has the tables of `tools/board_test.py modes` from a board with
  PSRAM and from one without. See [Releases](docs/en/releases.md).
