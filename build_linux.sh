#!/usr/bin/env bash
set -eu

OUT="${1:-blockies}"
SRC="ethereum-blockies-xterm.h"

if [ ! -f "$SRC" ]; then
  echo "error: $SRC not found in current directory" >&2
  exit 1
fi

cc -x c -std=c99 -Wall -Wextra -pedantic \
  -DXTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION \
  -DXTERM_ETHEREUM_BLOCKIES_TEST_MAIN \
  "$SRC" -lm -o "$OUT"

printf 'built: ./%s\n' "$OUT"
printf '\n'
printf 'examples:\n'
printf '  ./%s example-seed\n' "$OUT"
printf '  ./%s -safe example-seed\n' "$OUT"
printf '  ./%s -256 0x1234567890abcdef1234567890abcdef12345678\n' "$OUT"
printf '  ./%s -evm 5Aaeb6053F3E94C9b9A09f33669435E7Ef1BeAed\n' "$OUT"
printf '  ./%s -sha256 JA1UMW\n' "$OUT"
printf '  ./%s -sha256=64 JA1UMW\n' "$OUT"
