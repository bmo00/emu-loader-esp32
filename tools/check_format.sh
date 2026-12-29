#!/usr/bin/env bash
# The format checks of the project (docs/en/building.md, "Code style"): the job Code format of CI runs
# this script, and so can anyone before a push. The tools are looked for in the PATH, and in
# .tools/host/bin, .tools/node and tools/node_modules when they are there; their versions are in
# tools/requirements-dev.txt (pip install -r) and tools/package.json (npm install --prefix tools).
set -euo pipefail
cd "$(dirname "$0")/.."
for dir in .tools/host/bin .tools/node/node_modules/.bin tools/node_modules/.bin; do
  if [ -d "$dir" ]; then PATH="$PWD/$dir:$PATH"; fi
done
prettier=(npx prettier)
if command -v prettier >/dev/null; then prettier=(prettier); fi

status=0
step() {
  echo "== $1"
  shift
  if ! "$@"; then status=1; fi
}

# every C and C++ file of the repository but the copy of qrcodegen, which is kept as its author wrote it
mapfile -t c_files < <(git ls-files -- '*.c' '*.cpp' '*.h' ':!main/net/qrcodegen.*')
step "C and C++ (clang-format)" clang-format --dry-run --Werror "${c_files[@]}"
step "Python (ruff format)" ruff format --check tools tests
step "Python (ruff check)" ruff check tools tests
step "Shell (shfmt)" shfmt -i 2 -ci -bn -d tests/run.sh tools/*.sh
step "Shell (shellcheck)" shellcheck tests/run.sh tools/*.sh
step "Workflows (actionlint)" actionlint .github/workflows/*.yml
step "JavaScript, HTML and YAML (prettier)" "${prettier[@]}" --check web/*.html web/*.js web/install/*.html web/install/*.js tools/*.js \
  main/net/page.html tools/package.json .github/workflows/*.yml .github/ISSUE_TEMPLATE/*.yml .github/dependabot.yml
exit "$status"
