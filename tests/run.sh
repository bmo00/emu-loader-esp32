#!/usr/bin/env bash
# Builds and runs the PC tests, then the tests of the tools (tests/test_tools.py).
#   CXX          the compiler, e.g. CXX="python -m ziglang c++"
#   MINIZ_DIR    the copy of miniz in ESP-IDF (the inflate code of the firmware), when ESP-IDF is not
#                there: the folder flasher_stub of its esptool
#   TEST_FLAGS   more compiler options, e.g. "-fsanitize=address,undefined"; the heap each test takes
#                is then not measured (the sanitizers have their own malloc)
#   TEST_REPORT  file the table of the tests is added to, as Markdown
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -z "${CXX:-}" ]; then
  if [ -x .tools/host/bin/python ]; then CXX=".tools/host/bin/python -m ziglang c++"; else CXX=c++; fi
fi
idf=${IDF_PATH:-.tools/esp-idf}
miniz=${MINIZ_DIR:-$idf/components/esptool_py/esptool/flasher_stub}
flags=${TEST_FLAGS:-}
wraps= # only when linking: ziglang links each object too, and malloc would call itself
if [ -z "$flags" ]; then
  flags=-DTEST_MEMORY
  wraps="-Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free"
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/sd"
python3 tests/make_zips.py "$work/zips"

includes=(-Imain)
for folder in board card common flash net screen; do includes+=("-Imain/$folder"); done

# The files of main/ that a test uses (main/sources.txt)
sources() { sed -n "/^#/d; s/^\\([^ ]*\\) .*\\<$1\\>.*/main\\/\\1/p" main/sources.txt; }

# Compiles the files of a test, as many at once as there are processors: compile <folder of the objects> <options> --
# <files>. Its objects are <folder>/*.o
compile() {
  local out=$1 options=()
  shift
  while [ "$1" != -- ]; do
    options+=("$1")
    shift
  done
  shift
  mkdir -p "$out"
  # shellcheck disable=SC2016  # the $ are of the shell that xargs starts
  printf '%s\n' "$@" | OUT=$out CXX=$CXX xargs -P "$(nproc)" -I{} bash -c \
    'file=$1; shift; name=${file//\//_}; exec $CXX -std=gnu++11 -Wall -Werror "$@" -c "$file" -o "$OUT/$name.o"' \
    compile {} "${options[@]}" "${includes[@]}" -I"$miniz/include"
}

# shellcheck disable=SC2086  # the compiler and its options are lists of words
$CXX -x c -w -c "$miniz/miniz.c" -I"$miniz/include" -o "$work/miniz.o"
# shellcheck disable=SC2046,SC2086
compile "$work/pc" $flags -DSD_ROOT="\"$work/sd\"" -DZIPS="\"$work/zips\"" \
  -DNVS_SAMPLE='"tests/data/nvs-sample.bin"' \
  -DNVS_ESPECTRUM='"tests/data/nvs-espectrum.bin"' -- tests/test.cpp tests/test_*.cpp $(sources pc)
# shellcheck disable=SC2086
$CXX $flags $wraps "$work"/pc/*.o "$work/miniz.o" -o "$work/test"
# The FTP server of the WiFi mode, for a real client
# shellcheck disable=SC2046,SC2086
compile "$work/ftp_objects" -pthread ${TEST_FLAGS:-} -DSD_ROOT="\"$work/ftp\"" -- tests/ftp_server.cpp $(sources ftp)
# shellcheck disable=SC2086
$CXX -pthread ${TEST_FLAGS:-} "$work"/ftp_objects/*.o "$work/miniz.o" -o "$work/ftp_server"

# The three at once; what each one says, in order
"$work/test" >"$work/pc.log" 2>&1 &
pc=$!
python3 tests/test_ftp.py "$work/ftp_server" "$work/ftp" >"$work/ftp.log" 2>&1 &
ftp=$!
python3 -m unittest -q tests/test_tools.py >"$work/tools.log" 2>&1 &
tools=$!
status=0
wait "$pc" || status=1
cat "$work/pc.log"
wait "$ftp" || status=1
cat "$work/ftp.log"
wait "$tools" || status=1
cat "$work/tools.log"
exit "$status"
