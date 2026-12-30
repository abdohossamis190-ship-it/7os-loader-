#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
CXX=${CXX:-clang++}
OUT=${TMPDIR:-/tmp}/7osml-pe-delay-import-test
"$CXX" -std=c++17 -Wall -Wextra -Werror \
    "$ROOT/tests/pe_delay_import_test.cpp" "$ROOT/port/pe/image.cpp" \
    -o "$OUT"
"$OUT"
