#!/usr/bin/env bash
# Builds the loader with /api/memtest (tools/test_memory.cpp), which leaves it short of memory on purpose,
# for "tools/board_test.py edges". Never for a release.
# Usage: tools/build_edges.sh [nopsram]   (after ". .tools/env.sh"); nopsram: also with the PSRAM not found
set -euo pipefail
cd "$(dirname "$0")/.."
dir=build-edges
options=(-D LOADER_TEST_MEMORY=1)
if [ "${1:-}" = nopsram ]; then
  dir=build-edges-nopsram
  options+=(-D LOADER_TEST_NO_PSRAM=1)
fi
idf.py -B "$dir" -D SDKCONFIG="${SDKCONFIG:-$dir/sdkconfig}" "${options[@]}" build
