#!/bin/sh
set -eu

CC="${CC:-gcc}"
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
BIN="/tmp/project_board_host_tests"

"$CC" -std=c11 -Wall -Wextra -Werror \
  -I"$ROOT/tests/host/stubs" \
  -I"$ROOT/main" \
  "$ROOT/tests/host/test_main.c" \
  "$ROOT/tests/host/stubs/fake_nvs.c" \
  "$ROOT/main/core/util.c" \
  "$ROOT/main/core/config.c" \
  "$ROOT/main/core/nvs_storage.c" \
  -o "$BIN"

"$BIN"
rm -f "$BIN"
