# Building

[README](../../README.md) · [How the loader works](technical.md) · [Español](../es/building.md)

For whoever wants to build the loader or change it.

## Firmware
ESP-IDF 4.4.8 with Arduino-ESP32 2.0.17, FabGL, Bluepad32 4.2.0 and its BTstack as components, which
`tools/get_components.sh` downloads and patches (`patches/`):

    bash tools/get_components.sh
    npm install --prefix tools && tools/node_modules/.bin/playwright install chromium
    node tools/make_assets.js
    idf.py build

- `tools/make_assets.js` downloads the logos of ESPectrum, CPCESP and MSPX (used with the permission of
  their author, not stored in this repository), draws the flags, and writes `main/generated/assets.inc`; without it the firmware builds and the menu shows
  text.
- The WiFi mode is in `main/net/`; its page, `main/net/page.html`, is built into the app compressed.
- `sdkconfig.defaults`: one binary for every board, with PSRAM support and the Bluetooth controller
  (see [Memory](technical.md#memory)); WiFi data kept out of NVS and small WiFi and TLS buffers;
  newlib-nano formatting, no IDF log or error name strings and silent assertions, to keep the image
  small.
- `main/linker.lf` groups the static memory of the WiFi code and of the Bluetooth host, which the menu
  gives to the heap (`main/common/netmem.cpp`).

### Patches
| Patch | Why |
|---|---|
| `fabgl-keyboard-boot-keys.patch` | removes the "set scancode set 2" command FabGL sends after resetting the keyboard; many keyboards forget the keys held down after it (ESPectrum's FabGL does the same) |
| `fabgl-keyboard-joystick.patch` | the codes of DB9 adapters (DB9 to PS/2, such as the ESPjoy) as joystick keys |
| `fabgl-composite-sync.patch` | composite sync for the CRT modes as ESPectrum gives it: H xor V on the HSync pin, active low, and the VSync pin held at 1, setting `csync` |
| `fabgl-drawing-out-of-iram.patch` | the drawing code of the 64 colour controller out of IRAM, which the Bluetooth controller needs |
| `fabgl-without-float-modeline.patch` | the clock of a video mode read by hand: it was the only number with decimals read with `sscanf`, whose code the loader leaves out (`main/common/smallc.c`, 17 KB) |
| `fabgl-without-unused-drawing.patch` | no ellipses, paths, wide lines, scrolls nor copies of a rectangle, which the loader never draws (19 KB with the trigonometry of the C library) |
| `fabgl-identify-mouse.patch` | `PS2Device::probe` and `echo`: what answers on a PS/2 port (nothing, a keyboard or a mouse) and whether a keyboard is still there. A mouse is left with its reports off, so that its movements are not read as keys |
| `fabgl-plug-detect.patch` | `PS2Device::plugged`: a device plugged in, seen in its self test among the scancodes, without a command that a DB9 adapter could not read |
| `fabgl-start-without-reset.patch` | the keyboard can start without the reset of FabGL, and a command can have its own time limit: the menu opens sooner |
| `fabgl-small-layouts.patch` | virtual keys in 2 bytes instead of 4: the tables of the keyboard layouts take half (10 KB) |
| `fabgl-viewport-position.patch` | the place of the picture inside the visible area, and `moveViewPort` to move it: the picture is centred in the CRT modes without a bigger frame buffer |
| `fabgl-one-blank-between-lines.patch` | one DMA buffer for the blank between two lines instead of two: 5.2 KB of internal RAM less in the VGA modes and 2.3 KB in the CRT ones |
| `btstack-*.patch`, `bluepad32-*.patch` | only what pads and keyboards need is built (no audio, mesh, console or boards of Bluepad32), small buffers reserved when Bluetooth starts, the keys in the `ldrnvs` partition instead of the settings of the emulator |

## Tests and CI
- `tests/run.sh` builds the parts that do not depend on the ESP32 (catalogue, `loader.ini`, card
  storage, flash writing, fingerprints, video modes, zip reading, file names of the web page, pads,
  keyboard reports, Bluetooth pairings shared with the emulators) for the PC and runs them, with the copy
  of miniz in ESP-IDF for inflate and zips made by `tests/make_zips.py`. It uses `c++`, or
  `CXX="python -m ziglang c++"` after `pip install -r tools/requirements-dev.txt`. `testTextWidths` checks that every text
  fits its place in every language and with every keyboard (from `main/screen/layout.h`).
  `tests/test_tools.py` follows: the tools the workflows depend on (release notes, the plan of CI,
  the size table) and that the generated files (`main/card/firmware_db.inc`, `main/card/loader_ini.inc`) are
  up to date. Each test prints its time and the heap it took on the PC; `TEST_FLAGS` builds them with
  other options, such as the sanitizers.
- Every push and pull request runs `.github/workflows/ci.yml`, whose jobs run at once and only when
  the change asks for them (`tools/ci_plan.py`: the docs alone build nothing):

  | Job | What it does |
  |---|---|
  | Plan | what changed and what runs; says if merging publishes a release, and then checks the section of the version in `CHANGELOG.md` (dated, for a pull request to `main`) |
  | Commits | `tools/check_commits.py`: the titles as Conventional Commits, and no merge commits nor lines added by assistants ([Contributing](../../CONTRIBUTING.md)) |
  | Code format | `tools/check_format.sh` |
  | Tests | the PC tests twice (`tests.yml`): with Zig, measuring the heap, and with GCC and its address and undefined behaviour sanitizers |
  | Web pages | `tools/web_preview.js` in the five languages and `tools/installer_preview.js`; the screenshots are kept as an artifact |
  | Build | the firmware and the test build without PSRAM (`build.yml`), then `tools/check_sizes.py`: binary, static RAM (also what is left in the menu) and IRAM against [`tools/size_budget.json`](../../tools/size_budget.json), the sizes of `main` and the latest release. A limit passed fails the job. The ELF and the map file are kept 14 days, to decode a fault of that build |
  | Report | the sizes and the release note, as one comment on the pull request |
  | CI | fails if any of the others did: the one check to require in the branch rules |

  Each job writes its table to the summary of the run. A push to a branch with an open pull request
  is checked by the pull request alone.
- The static sizes are the same with and without PSRAM (one firmware for both). The free memory of a
  running board is measured on it: `tools/board_test.py memory --host <address> --save with.json`,
  and `--baseline` to compare two builds or two boards.
- Changes reach `main` through a pull request. The versions of the tools CI uses are in
  `tools/requirements-dev.txt` and `tools/package.json`; Dependabot proposes their updates, and the
  ones of the actions, once a month.

## Code style
The format is set by tools, with their settings at the root of the repository, and checked by CI
(job *Code format*):

| Code | Tool | Settings | Format | Check |
|---|---|---|---|---|
| C and C++ (all but `main/net/qrcodegen.*`, a copy) | clang-format 23 | `.clang-format` | `clang-format -i $(git ls-files '*.c' '*.cpp' '*.h' ':!main/net/qrcodegen.*')` | `--dry-run --Werror` |
| Python (`tools/`, `tests/`) | ruff | `ruff.toml` | `ruff format tools tests` | `ruff check tools tests` |
| Shell (`tools/*.sh`, `tests/run.sh`) | shfmt, shellcheck | options in `tools/check_format.sh` | `shfmt -i 2 -ci -bn -w tests/run.sh tools/*.sh` | `shellcheck tests/run.sh tools/*.sh` |
| JavaScript, HTML and the YAML of `.github/` | prettier 3 | `.prettierrc.json` | `prettier --write web/*.html web/*.js web/install/*.html web/install/*.js tools/*.js main/net/page.html .github/workflows/*.yml .github/ISSUE_TEMPLATE/*.yml .github/dependabot.yml` | `--check` |
| Workflows (`.github/workflows/`) | actionlint | | | `actionlint .github/workflows/*.yml` |

`tools/check_format.sh` runs every check, as the job *Code format* does: run it before a push.

The rules the tools do not cover:
- **Modules**: one `.h`/`.cpp` pair per job. The `.h` starts with what the module does and documents
  each public function: what it does, its arguments and its result. The `.cpp` includes its own
  header first, then the C and C++ library, the frameworks (ESP-IDF, Arduino, FabGL, Bluetooth) and
  the headers of the project (clang-format keeps this order). Modules that say *plain C++, tested on
  the PC* do not use ESP-IDF and are part of `tests/run.sh`. A new file goes in `main/sources.txt`, the only list of
  them, with the tests that use it, and in the folder of what it does ([Parts of the program](technical.md#parts-of-the-program)).
  What the files of a split module share is in its `*parts.h` (`swapparts.h`, `webparts.h`).
- **Lists of what is on the card or comes from the network**: `addWithRoom` (`main/common/room.h`) and not `push_back`. Without
  PSRAM a list that grows past the memory restarts the board, so it stops growing and what is left out is told.
- **Names**: types `PascalCase`, functions and variables `camelCase`, constants and enumerators
  `UPPER_CASE`, files in lower case.
- **Constants**: `constexpr` with a type. `#define` only for paths built by joining strings
  (`LOADER_DIR "/settings"`) and for conditional compilation.
- **Comments** in English. Above a function, type or block: what it does and why, starting with a
  capital letter. At the end of a line: a short note in lower case. No history of changes, no
  commented-out code.
- **No compatibility code** for files or settings of versions of the loader no longer in use.
- **Shared helpers** instead of copies: text in `text.h`, files of the card in `store.h`.
- **Long functions** are split into steps with a name (see `main.cpp`: start-up, video mode,
  catalogue, booting, menu loop).
- **Python**: every script starts with a docstring that says what it does and how it is used, has a
  `main()` called under `if __name__ == "__main__"`, type hints and a docstring on every function,
  constants in `UPPER_CASE` and `pathlib` for files; only the standard library, except pyserial and
  esptool in `board_test.py`. The scripts run inside the ESP-IDF 4.4 container (`check_sizes.py`,
  `remove_release.py`, `tests/make_zips.py`) start with `from __future__ import annotations`, for its
  Python 3.8.
- **Workflows**: short steps with a name; what takes more than a few lines is a script of `tools/`
  that can also be run by hand (`package_release.sh`, `pages_site.py`, `remove_release.py`).
- **Shell**: `set -euo pipefail`, a comment at the top with what the script does and how it is used,
  one function per job.
- **Web**: `main/net/page.html` and `web/` have no build step and no dependencies but the copy of
  esptool-js in `web/install/esptool-js/`.

## Home page and web installer
`web/` is the site on GitHub Pages: the [home page](https://bmo00.github.io/emu-loader-esp32/)
(`index.html` with its texts in English, `home.js` with the other languages; its screenshots are those
of `docs/images/`) and, in `web/install/`, the
[web installer](https://bmo00.github.io/emu-loader-esp32/install/), a static page that flashes the
board from the browser over Web Serial with [esptool-js](https://github.com/espressif/esptool-js)
(`web/install/esptool-js/bundle.js`, its npm package 0.7.1, unchanged).

`.github/workflows/pages.yml` publishes them with `loader-full-<version>.bin` of the latest three
releases, and of a test version newer than them, and their list, `versions.json` (size and SHA-256,
checked by the installer): the browser cannot download the files of the releases from another site. It runs after every release, by hand, or when `web/` or
the screenshots change on `main`. `tools/installer_preview.js` checks both pages in a browser without
a board.

## Releases
Made by `.github/workflows/release.yml`:

- **Automatically**, when a change of `version.txt` reaches `main`: the pull request that prepares a
  version (its number in `version.txt`, its section in [`CHANGELOG.md`](../../CHANGELOG.md) with the
  date) is the release, published when it is merged. CI says so on the pull request, and fails if
  the section or its date is missing or the version is already released.
- **By hand** (Actions -> Release -> Run workflow), from a branch, tag or commit: test versions
  (`1.2.0-beta1` is published as a prerelease, with the section of 1.2.0), drafts, or a release
  built again with the `replace` option (`tools/remove_release.py`). The optional `version` input
  names the run and must match `version.txt`.

The section is made from the issues of the milestone of the version, once all of them are closed:

    tools/make_changelog.py 1.2.0 --write

Each issue has a part *Changelog* with the line the users read (`none` leaves it out). The script groups them by the
type of the issue, links each one and stops if an issue is open or has no line. Read the result before the
pull request.

Before a version is published, its build is tried on real boards in every video mode, because each one leaves
another amount of memory (1.1.1 failed only in VGA without PSRAM):

    tools/board_test.py modes --host <address> --save modes.md

It gives every signal, one after another: switch a 15 kHz television off first, as the VGA modes are not for it.

The pull request of the version has the table of a board with PSRAM and the one of a board without, with every
mode *ok*. CI has no board and cannot check it.

The tag is `v<version>` and the description is the section of the changelog
(`tools/release_notes.py`). The tests and the build run at once, without the compiler cache; only the
last job can write to the repository, and it publishes with the GitHub CLI. The files come from
`tools/package_release.sh`, which can also be run by hand after a build: the images, `SHA256SUMS`
and `debug-<version>.zip` (the ELF and the map file, to decode the addresses of a fault in
`loader.log`). After a release (not a draft) the web installer is published again
(`tools/pages_site.py`).

## Tools
| Tool | Use |
|---|---|
| `tools/get_components.sh` | downloads the components of the firmware and applies `patches/` to them |
| `tools/make_assets.js` | downloads the logos, draws the flags and writes `main/generated/assets.inc` |
| `tools/check_firmware.py <files or folders>` | which emulator images (`.bin`, `.upg`, or inside `.zip`) fit the emulator slot, and their version and origin in the fingerprint database |
| `tools/video_modes.py <files or folders>` | prints the video mode table, size and SHA-256 of each image (`.bin`, or inside `.zip`) |
| `tools/make_db.py revision` | raises the revision of `tools/firmware.db` after an edit by hand (CI asks for it) |
| `tools/make_db.py add [--origin github\|patreon\|web\|private] <folders>` | adds images to the fingerprint database, and the `.upg` of every `.bin` of ESPectrum 1.2 or later; `tools/make_db.py` regenerates `main/card/firmware_db.inc` |
| `tools/make_ini.py` | makes `main/card/loader_ini.inc` from `tools/loader.ini.example`: the `loader.ini` the loader creates is that file, compressed in the program (the PC tests check they match) |
| `tools/make_page.py <page.html> <page.html.gz>` | the page of the WiFi mode as it goes in the program: minified and compressed (the build runs it). It takes two optional parts, and says so when one is missing: the packages of `tools/minify_page.js` (4.7 KB less; without them, only the indentation and the comments go) and Zopfli (`pip install zopfli`, 2.5 KB less) |
| `tools/minify_page.js` | minifies that page: HTML, CSS and script, with the texts of each language together, which compress better (`make_page.py` runs it; `npm install --prefix tools`, Node 22.13 or later) |
| `tools/nvs_dump.py <source> [<other>]` | the settings in an NVS partition (an `nvs.bin` the loader saves, or a whole flash backup), or only what differs between two |
| `tools/make_logo.py <image.png> <folder> [<card>]` | makes the logo of an emulator for the menu, as the web page does: `<card>/.loader/logos/<folder>.img` |
| `tools/extra_logos.js` | draws the logos of [Extra emulators](extra-emulators.md) that have none into `docs/extra-emulators/logos`, and writes them and the published ones into `out/assets` for `preview.js` |
| `tools/preview.js` | renders the screens into `out/preview`, with the QR code of `tools/qr_preview.c` (the images in `docs/images` come from it; `PREVIEW_VERSION=1.0.0` sets the version shown) |
| `tools/web_preview.js [language]` | serves the web page with a simulated API, tests uploads, renames and deletions in a browser and saves `out/preview/web-<language>.png` |
| `tools/installer_preview.js` | serves the web installer with simulated versions, checks it in a browser and saves `out/preview/installer-<language>.png` |
| `tools/keyboards.js` | draws the keyboards of [Emulator keyboards](keyboards.md) into `docs/images/keyboard-<emulator>-<language>.png` |
| `tools/demo_preview.sh` | renders frames of the thanks screen into `out/preview/demo.png` (with `tools/demo_preview.js`) |
| `tools/board_test.py` | tests on a real board: serial output with a summary, chip, backup and check of the flash (esptool), the web API (reading, and with `--write` a test folder on the card), flashing from the WiFi mode, the memory of the WiFi mode as a table, `modes`: a download, a search and the memory in every video mode, which a release needs; and `edges`: the board short of memory on purpose, level by level |
| `tools/build_edges.sh [nopsram]` | test build for `board_test.py edges`, with `/api/memtest` (`tools/test_memory.cpp` and `.h`); `nopsram`, also with the PSRAM chip not found. Never for a release |
| `tools/build_nopsram.sh` | test build that does not find the PSRAM chip (`tools/test_nopsram.c`), to try a board without PSRAM on one that has it. Never for a release |
| `tools/check_sizes.py` | sizes after a build, against the limits, the sizes of `main` (`--baseline`) and the latest release |
| `tools/check_format.sh` | the format checks, as the job *Code format* |
| `tools/check_commits.py [<range>]` | checks the commits of a branch against [Contributing](../../CONTRIBUTING.md) |
| `tools/ci_plan.py` | what a run of CI has to do for the files that changed, and what merging does to the releases |
| `tools/make_changelog.py <version> [--write] [--draft]` | the section of `CHANGELOG.md` for a version, from the closed issues of its milestone (needs `gh`); `--draft` shows it with issues still open |
| `tools/release_notes.py <version> [--dated]` | prints the section of `CHANGELOG.md` for a version; `--dated` fails if its heading has no date |
| `tools/package_release.sh <version>` | packs a build into the files of a release in `dist/`: `loader-full`, `loader`, bootloader, `loader.ini.example`, `debug-<version>.zip`, `SHA256SUMS` |
| `tools/pages_site.py --repo <owner/repo>` | builds the site: the home page and the installer (`web/`), its screenshots, the full image of the latest three releases and `versions.json` |
| `tools/remove_release.py <tag> [--replace]` | deletes a release and its tag before it is published again (only with `--replace` if the release exists) |

Tools only used to build, test or make the screenshots (not in the firmware):

| Tool | Use | License |
|---|---|---|
| [esptool](https://github.com/espressif/esptool) | merging the release images | GPL v2 |
| [Playwright](https://github.com/microsoft/playwright) and Chromium | artwork, screenshots, web page tests | Apache 2.0, BSD 3-clause |
| [esptool-js](https://github.com/espressif/esptool-js) (with pako) | the web installer, in `web/install/` | Apache 2.0 (pako: MIT and Zlib) |
| GitHub Actions: `actions/configure-pages`, `actions/upload-pages-artifact`, `actions/deploy-pages` | publishing the web installer | MIT |
| [Zig](https://ziglang.org) (`ziglang` package) | C++ compiler of the PC tests | MIT |
| GitHub Actions: `actions/checkout`, `actions/setup-node`, `actions/setup-python`, `actions/cache`, `actions/upload-artifact`, `actions/download-artifact` | CI and release workflows | MIT |
