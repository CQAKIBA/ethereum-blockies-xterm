[日本語版](/README_ja.md)

# ethereum-blockies-xterm

`ethereum-blockies-xterm` is a small single-header C library and test CLI for generating JavaScript-compatible Ethereum-style Blockies and rendering them in xterm-style ANSI terminals.

It is designed for embedded and terminal-oriented use cases:

- single-header library
- deterministic output from arbitrary seed strings
- JavaScript-compatible Ethereum Blockies core algorithm
- truecolor, xterm 256-color, and monochrome ASCII output
- optional terminal-safe color adjustment mode
- optional EVM address normalization for seed input
- optional SHA-256 seed normalization for short or irregular input strings

## Files

- `ethereum-blockies-xterm.h` — single-header library and optional test CLI
- `build_linux.sh` — helper script to build the CLI on Unix-like systems
- `build_windows.sh` — MinGW cross-build helper from Unix-like systems
- `build_windows.bat` — GCC/MinGW build helper on Windows

## Build

```bash
chmod +x build_linux.sh
./build_linux.sh
```

The script builds this executable by default:

```bash
./blockies
```

You can also choose a different output name:

```bash
./build_linux.sh teb
```

## Direct build command

```bash
cc -x c -std=c99 -Wall -Wextra -pedantic \
  -DXTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION \
  -DXTERM_ETHEREUM_BLOCKIES_TEST_MAIN \
  ethereum-blockies-xterm.h -lm -o blockies
```

## CLI usage

```text
blockies [options] <seed>
```

### Options

```text
--- Options ---
layout:
    -s <n>      grid size (default: 8)
    -w <n>      block width in chars (default: 2)
    -h <n>      block height in rows (default: 1)
    -b <n>      border blocks (default: 1)
color:
    -256        render with xterm 256 colors
    -ascii      render in monochrome ASCII
    -safe       keep pattern but push colors apart if too close
seed:
    -evm        normalize input as lowercase 0x + 40 hex digits
    -sha256     hash seed with SHA-256 and use first 42 hex chars
    -sha256=<n> hash seed with SHA-256 and use first <n> hex chars
output:
    -no-info    suppress seed/color metadata
    -help       show this help
```

## Examples

```bash
./blockies example-seed
./blockies -safe example-seed
./blockies -256 0x1234567890abcdef1234567890abcdef12345678
./blockies -ascii -safe example-seed
./blockies -evm 5Aaeb6053F3E94C9b9A09f33669435E7Ef1BeAed
./blockies -sha256 JA1UMW
./blockies -sha256=64 JA1UMW
```

## Library usage

```c
#define XTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION
#include "ethereum-blockies-xterm.h"

uint8_t image[8 * 8];
mb_blockies_t ctx;
mb_color_t bg, fg, spot;

mb_blockies_init(&ctx, "example-seed", 8, image, sizeof(image));
mb_blockies_generate_ex(&ctx, &bg, &fg, &spot, MB_COLOR_MODE_SAFE);
mb_blockies_print_ansi_truecolor(stdout, &ctx, bg, fg, spot, 2, 1, 1);
```

## Color modes

### `MB_COLOR_MODE_COMPAT`

Uses the JavaScript-compatible generated colors as-is.

### `MB_COLOR_MODE_SAFE`

Keeps the same generated pattern, but adjusts foreground and spot colors if they are too close to the background.

This mode is intended for real terminal use, where some original Blockies color combinations can become nearly invisible.

## Seed normalization

### `-evm`

Normalizes an EVM address-like input to:

```text
0x + 40 lowercase hexadecimal digits
```

### `-sha256`

Hashes the input seed with SHA-256 and uses the first 42 lowercase hex characters.

This is useful for short identifiers such as amateur radio callsigns, hostnames, usernames, or arbitrary labels, where raw Blockies seed behavior can otherwise vary with input length.

### `-sha256=<n>`

Hashes the input seed with SHA-256 and uses the first `n` lowercase hex characters, where `1 <= n <= 64`.

This lets you choose a fixed seed length without changing the original Blockies algorithm itself.

## Notes

- `-safe` changes colors only. It does not change the generated Blockies pattern.
- `-evm` and `-sha256` are optional preprocessing steps. By default, the seed is the input string exactly as given.
- If both are used, EVM normalization happens first, then SHA-256 is applied.
- On many systems, the math library link flag `-lm` is required.
- Some terminals do not support truecolor. In those cases, try `-256` or `-ascii`.

## Compatibility note

This implementation was visually verified against multiple outputs from the Blockie Picker site:

https://eth-button.github.io/blockie-picker/

## License

MIT License

Copyright (c) 2026 Daisuke JA1UMW / CQAKIBA.TOKYO
