# ethereum-blockies-xterm

`ethereum-blockies-xterm` は、JavaScript互換の Ethereum系 Blockies を生成し、xterm系 ANSI ターミナルへ表示するための、単一ヘッダ構成の小さな C ライブラリ兼テスト用CLIです。

組み込み機器や端末表示用途を想定しており、次の特徴があります。

- 単一ヘッダライブラリ
- 任意の seed 文字列から決定的に同じパターンを生成
- JavaScript互換の Ethereum Blockies コアアルゴリズム
- TrueColor / xterm 256色 / モノクロ ASCII 出力対応
- 端末表示向けの安全な色補正モード
- EVMアドレスを seed 用に正規化する補助機能
- 短い文字列向けの SHA-256 seed 正規化

## 同梱ファイル

- `ethereum-blockies-xterm.h` — 単一ヘッダライブラリ本体と、オプションのテストCLI
- `build_linux.sh` — Unix系環境向けのビルドスクリプト
- `build_windows.sh` — Unix系環境から MinGW で Windows 向けクロスビルド
- `build_windows.bat` — Windows 上で GCC/MinGW を使ってビルド

## ビルド方法

```bash
chmod +x build_linux.sh
./build_linux.sh
```

デフォルトでは次の実行ファイルが生成されます。

```bash
./blockies
```

出力ファイル名を変えたい場合:

```bash
./build_linux.sh teb
```

## 直接ビルドする場合

```bash
cc -x c -std=c99 -Wall -Wextra -pedantic \
  -DXTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION \
  -DXTERM_ETHEREUM_BLOCKIES_TEST_MAIN \
  ethereum-blockies-xterm.h -lm -o blockies
```

## CLIの使い方

```text
blockies [options] <seed>
```

### オプション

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

## 使用例

```bash
./blockies example-seed
./blockies -safe example-seed
./blockies -256 0x1234567890abcdef1234567890abcdef12345678
./blockies -ascii -safe example-seed
./blockies -evm 5Aaeb6053F3E94C9b9A09f33669435E7Ef1BeAed
./blockies -sha256 JA1UMW
./blockies -sha256=64 JA1UMW
```

## ライブラリとして使う例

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

## 色モード

### `MB_COLOR_MODE_COMPAT`

JavaScript互換の生成色をそのまま使います。

### `MB_COLOR_MODE_SAFE`

生成されたパターンは変えず、前景色やスポット色が背景色に近すぎる場合だけ補正します。

Blockies 由来の色の組み合わせによっては、端末上でほとんど見えなくなる場合があるため、通常の端末表示用途ではこちらが実用的です。

## seed 正規化

### `-evm`

EVMアドレス風の入力を次の形式へ正規化します。

```text
0x + 40桁の小文字16進数
```

### `-sha256`

入力文字列を SHA-256 でハッシュし、先頭 42 文字の小文字16進文字列を seed として使います。

これは、アマチュア無線のコールサイン、ホスト名、ユーザー名、任意ラベルのような短い文字列に対して、元の Blockies の長さ依存の偏りを減らしたい場合に便利です。

### `-sha256=<n>`

入力文字列を SHA-256 でハッシュし、先頭 `n` 文字の小文字16進文字列を seed として使います。範囲は `1 <= n <= 64` です。

Blockies の本体アルゴリズムは変えずに、seed長だけ固定したい場合に使えます。

## 注意

- `-safe` は色のみ補正します。模様そのものは変更しません。
- `-evm` と `-sha256` は前処理オプションです。デフォルトでは入力文字列をそのまま seed に使います。
- 両方を指定した場合は、先に `-evm` を適用し、その後 `-sha256` を適用します。
- 多くの環境では `-lm` が必要です。
- TrueColor 非対応端末では `-256` や `-ascii` を使ってください。

## 互換性メモ

本実装は、以下の Blockie Picker サイトで生成した複数の Blockies と見た目一致を確認しています。

https://eth-button.github.io/blockie-picker/

## ライセンス

MIT License

Copyright (c) 2026 Daisuke JA1UMW / CQAKIBA.TOKYO
