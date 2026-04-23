#!/usr/bin/env bash
set -eu

OUT="${1:-blockies.exe}"
SRC="xterm_ethereum_blockies.h"
CC_BIN="${CC_BIN:-x86_64-w64-mingw32-gcc}"

if [ ! -f "$SRC" ]; then
  echo "error: $SRC not found in current directory" >&2
  exit 1
fi

if ! command -v "$CC_BIN" >/dev/null 2>&1; then
  echo "error: compiler not found: $CC_BIN" >&2
  echo "hint: install mingw-w64, or set CC_BIN to your MinGW compiler" >&2
  echo "example: CC_BIN=i686-w64-mingw32-gcc ./build_windows.sh blockies32.exe" >&2
  exit 1
fi

"$CC_BIN" -x c -std=c99 -Wall -Wextra -pedantic \
  -DXTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION \
  -DXTERM_ETHEREUM_BLOCKIES_TEST_MAIN \
  "$SRC" -o "$OUT"

printf 'built: ./%s\n' "$OUT"
printf '\n'
printf 'examples:\n'
printf '  wine ./%s --help\n' "$OUT"
printf '  wine ./%s --safe example-seed\n' "$OUT"
printf '  wine ./%s --256 0x1234567890abcdef1234567890abcdef12345678\n' "$OUT"
printf '  wine ./%s --evm-normalize 5Aaeb6053F3E94C9b9A09f33669435E7Ef1BeAed\n' "$OUT"
