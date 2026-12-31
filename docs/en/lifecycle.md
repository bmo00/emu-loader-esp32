# Lifecycle of a change

[README](../../README.md) · [Contributing](../../CONTRIBUTING.md) · [Releases](releases.md) · [Español](../es/lifecycle.md)

The whole life of a change, from the first idea to what is done after its version is published, and how the
[project on GitHub](https://github.com/users/bmo00/projects/2) is kept. How the code is written is in
[Contributing](../../CONTRIBUTING.md), and how a version is published in [Releases](releases.md).

## The phases

```mermaid
flowchart TB
  idea["Idea or fault<br/>an issue"] --> triage["Triage<br/>its data"]
  triage --> eval{"Evaluation<br/>is it worth it?"}
  eval -- "no" --> out["Discarded<br/>not planned"]
  eval -- "later" --> open["Open<br/>without a version"]
  open --> eval
  eval -- "yes" --> plan["Planning<br/>its milestone"]
  plan --> design["Design<br/>agreed in the issue"]
  design --> dev["Development<br/>a branch from main"]
  dev --> boards["Tests on boards"]
  boards -- "something fails" --> dev
  boards --> pr["Pull request<br/>Rebase and merge"]
  pr --> rel["Release<br/>milestone closed"]
  rel --> after["After the release"]
  after -- "new faults" --> idea
```

| Phase | What is done | It ends when | Status |
|---|---|---|---|
| Idea or fault | An issue is opened, with the form if it is a fault | It is in the project | `Todo`, set when it is added |
| Triage | Check that it is not repeated and that it can be understood; set its type, area and fields | Its data are complete | `Todo` or `Needs decision` |
| Evaluation | Weigh the benefit against the effort, the risk, the memory and size it takes, and what it would remove | It is accepted, left for later or discarded | `Needs decision` if something is open |
| Planning | Choose the issues of the next version and its [number](releases.md#its-number) | It has a milestone | The same |
| Design | Agree how it will work and write it in the issue; previews first if it changes a screen | Nothing is left to decide | `Todo` |
| Development | A branch from `main`, the code, its tests and its docs | The checks on the PC pass | `In Progress` |
| Tests on boards | Every video mode it touches, with and without PSRAM; results in the issue | Every acceptance criterion is met | `Testing` |
| Review and merge | Pull request to `main` with `Closes #<issue>`, CI, *Rebase and merge* | It is merged | `Ready`, then `Done` |
| Release | With the milestone closed, the pull request of the version | It is published | Its own issue, to `Done` |
| After the release | Install what was published on the boards, close the milestone, attend to new faults | New issues go to triage | None |

Nothing is programmed, built for a board or installed until the design of every issue of the version is agreed.
What changes the screen, the memory or the network is tried in every video mode, on a board with PSRAM and on one
without.

## The statuses
The status is the field *Status* of the project, and it is never repeated in a label.

```mermaid
stateDiagram-v2
  [*] --> Todo
  Todo --> NeedsDecision: something to decide
  NeedsDecision --> Todo: decided
  Todo --> InProgress: work starts
  InProgress --> Testing: only tests are left
  Testing --> InProgress: a test fails
  Testing --> Ready: every criterion is met
  Ready --> Done: merged
  NeedsDecision --> Done: discarded
  Todo --> Done: discarded
  NeedsDecision: Needs decision
  InProgress: In Progress
```

| Status | It means | It is left when |
|---|---|---|
| `Todo` | Everything is decided: it can be started | Work starts, or a question comes up |
| `Needs decision` | Something has to be decided before going on; the issue says what | It is decided and written in the issue |
| `In Progress` | Somebody is working on it | The code is done and the checks on the PC pass |
| `Testing` | Only the tests on boards are left | Every acceptance criterion is met, or one fails |
| `Ready` | Tried: it waits for its pull request to be merged | It is merged |
| `Blocked` | It waits for something from outside (a release of an emulator, a board, an answer); the issue says what | That arrives: it goes back to where it was |
| `Done` | Closed: done, or discarded | It is reopened |

`Blocked` can come at any phase.

GitHub makes these changes by itself:

- An issue added to the project gets `Todo`. A new issue is added by hand, and so are its sub-issues if the
  parent is in the project.
- An issue that is closed goes to `Done`, whoever closes it: a merged pull request with `Closes #<issue>`, or by
  hand.
- An issue moved to `Done` is closed.
- A pull request that is merged goes to `Done`, if it is in the project.
- An issue that gets a pull request linked goes to `In Progress`, also from `Ready`: after opening the pull
  request, it is set to `Ready` again by hand.

The others are set by hand: `Needs decision`, `In Progress`, `Testing`, `Ready` and `Blocked`.

## The data of an issue
An issue has to be enough to do the work without asking.

- **Title**, in English: the fault or the improvement.
- **Description**, with these parts: *Summary*, *Current behaviour*, *Expected behaviour*, *Scope*, *Technical
  notes*, *Acceptance criteria*, *How to test* (video modes, with and without PSRAM), *Related* and *Changelog*.
  *Changelog* is the line the users will read in `CHANGELOG.md`: `none` if they do not notice the change, `pending`
  while it is not written.
- **Type**: Bug (something works badly), Feature (something new, or a change of how it works) or Task (docs, tools,
  CI, tests, order in the code). It decides the [number of the version](releases.md#its-number).
- **Fields**:

  | Field | Values | How to choose |
  |---|---|---|
  | Priority | Urgent, High, Medium, Low | The order of work: Urgent goes before anything else |
  | Impact | High, Medium, Low | High: data are lost, it does not start, something main cannot be used, or nearly everybody notices it. Medium: it bothers or improves something for part of the users. Low: a rare case or a detail |
  | Effort | High, Medium, Low | The work and the tests it needs, compared with the other issues |
  | Start date | a date | The day work starts |
  | Target date | a date | The day it was finished, also when a pull request closes it |

- **Labels**, only to classify: `area/…` (the part of the loader; the docs are `area/docs`) and `board/no-psram`.
  Type, priority, impact and status are never labels. `help wanted` and `good first issue` are for whoever wants
  to help, and `dependencies` and `javascript` are set by Dependabot.
- **Milestone**: the version, with its number alone (`1.2.0`), only when it is decided. It says in which version the
  change was published.
- **Parent issue and sub-issues**, for work in several parts: each part is closed by its own pull request.

## Triage
It is done when a version is published, before choosing the next one, and whenever issues pile up. Each open issue
without a version is asked:

1. Is it repeated, or already done? Then it is closed with a link to the other.
2. Can it be understood and tried? If not, what is missing is asked for in a comment.
3. Are its type, area and fields right?
4. Is it worth it? The benefit, against the effort, the risk, the memory and the size of the firmware it takes
   (the build has [limits](building.md#tests-and-ci)) and what it would remove.

It ends in one of three ways:

| Result | What is done |
|---|---|
| A version | It gets its milestone and goes on to the design |
| Open, without a version | It waits for a later triage. A comment says why |
| Discarded | It is closed as *not planned* |

## Discarded issues
They are closed as *not planned*, with the reason in a comment, and their *Target date* is that day. In the project
they are `Done` as the ones that were made; they are told apart with the search `reason:"not planned"`. A discarded
issue can be reopened if something changes: it goes back to triage.

## Special cases
- **An urgent fault in a published version.** Its issue is Urgent and gets the milestone of a patch version. It
  is corrected from `main` and published alone; the new features wait in their branches, as versions are only
  published from `main`.
- **A change that does not reach its version.** It is moved to another milestone, so that this one can be closed.
  It is never published half done.
- **A change added to a version already started.** Only while the version is not published: its issue goes
  into the milestone, the boards are tried again in what it touches, and the number of the version changes if
  it is a Feature.
- **A pull request from outside.** It needs an issue too: one is opened for it if it comes without. It follows the
  same phases, and the tests on boards are done before it is merged, by whoever has them.
- **A security fault.** It is not reported in a public issue. Use *Report a vulnerability*, in the
  [*Security* tab](https://github.com/bmo00/emu-loader-esp32/security) of the repository: the report is private.
  Its issue is opened when the correction is published.
- **The issue of a version** (*Release x.y.z*, a Task, with `none` as its changelog) is in the project but out of
  the milestone, which has to be closed before publishing. The pull request of the version closes it.
