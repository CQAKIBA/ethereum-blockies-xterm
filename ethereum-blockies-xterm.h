/*
 * MIT License
 *
 * Copyright (c) 2026 Daisuke JA1UMW / CQAKIBA.TOKYO
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef XTERM_ETHEREUM_BLOCKIES_H
#define XTERM_ETHEREUM_BLOCKIES_H

/*
 * ethereum-blockies-xterm.h
 *
 * Embedded-friendly Ethereum Blockies generator for xterm-style ANSI terminals
 * and arbitrary seed strings, with ANSI terminal rendering helpers.
 *
 * Features:
 *   - single-header library
 *   - no dynamic allocation required by the library
 *   - deterministic output from input seed string
 *   - JavaScript-compatible Ethereum Blockies core algorithm
 *   - truecolor / xterm 256-color / monochrome ASCII output
 *   - optional terminal-safe color adjustment mode
 *   - optional EVM normalization
 *   - optional SHA-256 seed normalization
 *
 * Typical use:
 *
 *   #define XTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION
 *   #include "ethereum-blockies-xterm.h"
 *
 *   uint8_t image[8 * 8];
 *   mb_blockies_t b;
 *   mb_color_t bg, fg, spot;
 *
 *   mb_blockies_init(&b, "example-seed", 8, image, sizeof(image));
 *   mb_blockies_generate_ex(&b, &bg, &fg, &spot, MB_COLOR_MODE_SAFE);
 *   mb_blockies_print_ansi_truecolor(stdout, &b, bg, fg, spot, 2, 1, 1);
 *
 * Test CLI build:
 *
 *   cc -x c -std=c99 -Wall -Wextra -pedantic \
 *      -DXTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION \
 *      -DXTERM_ETHEREUM_BLOCKIES_TEST_MAIN \
 *      ethereum-blockies-xterm.h -lm -o blockies
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} mb_color_t;

typedef enum {
    MB_COLOR_MODE_COMPAT = 0,
    MB_COLOR_MODE_SAFE = 1
} mb_color_mode_t;

typedef struct {
    const char *seed;
    int size;
    uint8_t *image;
    size_t image_len;
    uint32_t randseed[4];
    mb_color_mode_t last_color_mode;
    int fg_adjusted;
    int spot_adjusted;
} mb_blockies_t;

int mb_blockies_init(mb_blockies_t *ctx,
                     const char *seed,
                     int size,
                     uint8_t *image,
                     size_t image_len);

void mb_blockies_seed(mb_blockies_t *ctx);

void mb_blockies_generate(mb_blockies_t *ctx,
                          mb_color_t *bg,
                          mb_color_t *fg,
                          mb_color_t *spot);

void mb_blockies_generate_ex(mb_blockies_t *ctx,
                             mb_color_t *bg,
                             mb_color_t *fg,
                             mb_color_t *spot,
                             mb_color_mode_t color_mode);

const char *mb_blockies_color_mode_name(mb_color_mode_t color_mode);

int mb_normalize_evm_address(const char *in, char *out, size_t out_len);

int mb_sha256_seed_hex(const char *in, char *out, size_t out_len, size_t out_hex_len);

uint8_t mb_blockies_get(const mb_blockies_t *ctx, int x, int y);

void mb_blockies_print_ansi_truecolor(FILE *out,
                                      const mb_blockies_t *ctx,
                                      mb_color_t bg,
                                      mb_color_t fg,
                                      mb_color_t spot,
                                      int block_width,
                                      int block_height,
                                      int border);

void mb_blockies_print_ansi_256(FILE *out,
                                const mb_blockies_t *ctx,
                                mb_color_t bg,
                                mb_color_t fg,
                                mb_color_t spot,
                                int block_width,
                                int block_height,
                                int border);

void mb_blockies_print_ascii(FILE *out,
                             const mb_blockies_t *ctx,
                             char bg_ch,
                             char fg_ch,
                             char spot_ch,
                             int block_width,
                             int block_height,
                             int border);

void mb_blockies_print_info(FILE *out,
                            const mb_blockies_t *ctx,
                            mb_color_t bg,
                            mb_color_t fg,
                            mb_color_t spot);

#ifdef __cplusplus
}
#endif

#endif /* XTERM_ETHEREUM_BLOCKIES_H */

#ifdef XTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION

#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef MB_BLOCKIES_CLAMP_INT
#define MB_BLOCKIES_CLAMP_INT(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
#endif

static int mb__is_hex_digit(char ch)
{
    return ((ch >= '0' && ch <= '9') ||
            (ch >= 'a' && ch <= 'f') ||
            (ch >= 'A' && ch <= 'F'));
}

static char mb__hex_to_lower(char ch)
{
    if (ch >= 'A' && ch <= 'F') {
        return (char)(ch - 'A' + 'a');
    }
    return ch;
}

static int32_t mb__rand32_signed_step(int32_t state[4])
{
    int32_t t = (int32_t)(state[0] ^ (state[0] << 11));
    state[0] = state[1];
    state[1] = state[2];
    state[2] = state[3];
    state[3] = (int32_t)(state[3] ^ (state[3] >> 19) ^ t ^ (t >> 8));
    return state[3];
}

static double mb__rand01(mb_blockies_t *ctx)
{
    int32_t state[4];
    uint32_t u;
    int i;

    for (i = 0; i < 4; ++i) {
        state[i] = (int32_t)ctx->randseed[i];
    }

    u = (uint32_t)mb__rand32_signed_step(state);

    for (i = 0; i < 4; ++i) {
        ctx->randseed[i] = (uint32_t)state[i];
    }

    return (double)u / 2147483648.0;
}

static void mb__hsl_to_rgb(double h_deg, double s_pct, double l_pct, mb_color_t *out)
{
    double c, x, m;
    double r1 = 0.0, g1 = 0.0, b1 = 0.0;
    double h, s, l;
    int r, g, b;

    if (!out) {
        return;
    }

    while (h_deg < 0.0) {
        h_deg += 360.0;
    }
    while (h_deg >= 360.0) {
        h_deg -= 360.0;
    }

    h = h_deg / 60.0;
    s = s_pct / 100.0;
    l = l_pct / 100.0;

    c = (1.0 - fabs(2.0 * l - 1.0)) * s;
    x = c * (1.0 - fabs(fmod(h, 2.0) - 1.0));
    m = l - c / 2.0;

    if (h < 1.0) {
        r1 = c; g1 = x;
    } else if (h < 2.0) {
        r1 = x; g1 = c;
    } else if (h < 3.0) {
        g1 = c; b1 = x;
    } else if (h < 4.0) {
        g1 = x; b1 = c;
    } else if (h < 5.0) {
        r1 = x; b1 = c;
    } else {
        r1 = c; b1 = x;
    }

    r = (int)((r1 + m) * 255.0 + 0.5);
    g = (int)((g1 + m) * 255.0 + 0.5);
    b = (int)((b1 + m) * 255.0 + 0.5);

    out->r = (uint8_t)MB_BLOCKIES_CLAMP_INT(r, 0, 255);
    out->g = (uint8_t)MB_BLOCKIES_CLAMP_INT(g, 0, 255);
    out->b = (uint8_t)MB_BLOCKIES_CLAMP_INT(b, 0, 255);
}

static mb_color_t mb__create_color(mb_blockies_t *ctx)
{
    mb_color_t c;
    double h = floor(mb__rand01(ctx) * 360.0);
    double s = mb__rand01(ctx) * 60.0 + 40.0;
    double l = (mb__rand01(ctx) + mb__rand01(ctx) + mb__rand01(ctx) + mb__rand01(ctx)) * 25.0;
    mb__hsl_to_rgb(h, s, l, &c);
    return c;
}

static void mb__rgb_to_hsl(mb_color_t c, double *h_deg, double *s_pct, double *l_pct)
{
    double r = c.r / 255.0;
    double g = c.g / 255.0;
    double b = c.b / 255.0;
    double maxv = r;
    double minv = r;
    double h = 0.0;
    double s = 0.0;
    double l;
    double d;

    if (g > maxv) maxv = g;
    if (b > maxv) maxv = b;
    if (g < minv) minv = g;
    if (b < minv) minv = b;

    l = (maxv + minv) * 0.5;
    d = maxv - minv;

    if (d > 0.0) {
        s = d / (1.0 - fabs(2.0 * l - 1.0));

        if (maxv == r) {
            h = 60.0 * fmod((g - b) / d, 6.0);
        } else if (maxv == g) {
            h = 60.0 * (((b - r) / d) + 2.0);
        } else {
            h = 60.0 * (((r - g) / d) + 4.0);
        }

        if (h < 0.0) {
            h += 360.0;
        }
    }

    if (h_deg) *h_deg = h;
    if (s_pct) *s_pct = s * 100.0;
    if (l_pct) *l_pct = l * 100.0;
}

static int mb__color_dist2(mb_color_t a, mb_color_t b)
{
    int dr = (int)a.r - (int)b.r;
    int dg = (int)a.g - (int)b.g;
    int db = (int)a.b - (int)b.b;
    return dr * dr + dg * dg + db * db;
}

static int mb__luma(mb_color_t c)
{
    return 299 * (int)c.r + 587 * (int)c.g + 114 * (int)c.b;
}

static int mb__needs_contrast_adjust(mb_color_t bg, mb_color_t fg)
{
    int dist2 = mb__color_dist2(bg, fg);
    int dluma = mb__luma(bg) - mb__luma(fg);
    if (dluma < 0) {
        dluma = -dluma;
    }
    return (dist2 < 3600) || (dluma < 28000);
}

static mb_color_t mb__adjust_against_bg(mb_color_t bg, mb_color_t c)
{
    double h, s, l;
    double bg_l;
    int i;
    mb_color_t best = c;

    mb__rgb_to_hsl(c, &h, &s, &l);
    mb__rgb_to_hsl(bg, NULL, NULL, &bg_l);

    for (i = 0; i < 24; ++i) {
        double target_l;
        double target_s;

        if (bg_l >= 50.0) {
            target_l = l - 6.0 * (double)(i + 1);
        } else {
            target_l = l + 6.0 * (double)(i + 1);
        }

        if (target_l < 8.0) target_l = 8.0;
        if (target_l > 92.0) target_l = 92.0;

        target_s = s;
        if (target_s < 55.0) {
            target_s = 55.0 + (double)(i * 2);
        }
        if (target_s > 100.0) target_s = 100.0;

        mb__hsl_to_rgb(h, target_s, target_l, &best);
        if (!mb__needs_contrast_adjust(bg, best)) {
            return best;
        }
    }

    {
        double fallback_l = (bg_l >= 50.0) ? 12.0 : 88.0;
        double fallback_s = (s < 65.0) ? 65.0 : s;
        if (fallback_s > 100.0) fallback_s = 100.0;
        mb__hsl_to_rgb(h, fallback_s, fallback_l, &best);
    }

    return best;
}

static int mb__rgb_to_xterm256(mb_color_t c)
{
    int r = c.r;
    int g = c.g;
    int b = c.b;
    int ri, gi, bi;
    int rc, gc, bc;
    int cube_index;
    int gray_avg;
    int gray_index;
    int gray_level;
    int dr, dg, db;
    int cube_dist, gray_dist;

    ri = (r * 5 + 127) / 255;
    gi = (g * 5 + 127) / 255;
    bi = (b * 5 + 127) / 255;

    rc = (ri == 0) ? 0 : 55 + 40 * ri;
    gc = (gi == 0) ? 0 : 55 + 40 * gi;
    bc = (bi == 0) ? 0 : 55 + 40 * bi;
    cube_index = 16 + 36 * ri + 6 * gi + bi;

    dr = r - rc;
    dg = g - gc;
    db = b - bc;
    cube_dist = dr * dr + dg * dg + db * db;

    gray_avg = (r + g + b) / 3;
    if (gray_avg < 8) {
        gray_index = 16;
        gray_level = 0;
    } else if (gray_avg > 248) {
        gray_index = 231;
        gray_level = 255;
    } else {
        gray_index = 232 + (gray_avg - 8 + 5) / 10;
        gray_index = MB_BLOCKIES_CLAMP_INT(gray_index, 232, 255);
        gray_level = 8 + (gray_index - 232) * 10;
    }

    dr = r - gray_level;
    dg = g - gray_level;
    db = b - gray_level;
    gray_dist = dr * dr + dg * dg + db * db;

    return (gray_dist < cube_dist) ? gray_index : cube_index;
}

typedef struct {
    uint8_t data[64];
    uint32_t datalen;
    uint64_t bitlen;
    uint32_t state[8];
} mb__sha256_ctx;

#define MB__ROTR32(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
#define MB__CH(x, y, z)  (((x) & (y)) ^ (~(x) & (z)))
#define MB__MAJ(x, y, z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))
#define MB__EP0(x)       (MB__ROTR32((x), 2) ^ MB__ROTR32((x), 13) ^ MB__ROTR32((x), 22))
#define MB__EP1(x)       (MB__ROTR32((x), 6) ^ MB__ROTR32((x), 11) ^ MB__ROTR32((x), 25))
#define MB__SIG0(x)      (MB__ROTR32((x), 7) ^ MB__ROTR32((x), 18) ^ ((x) >> 3))
#define MB__SIG1(x)      (MB__ROTR32((x), 17) ^ MB__ROTR32((x), 19) ^ ((x) >> 10))

static const uint32_t mb__sha256_k[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffAU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U
};

static void mb__sha256_transform(mb__sha256_ctx *ctx, const uint8_t data[64])
{
    uint32_t a, b, c, d, e, f, g, h;
    uint32_t t1, t2, m[64];
    size_t i;

    for (i = 0; i < 16; ++i) {
        m[i] = ((uint32_t)data[i * 4] << 24) |
               ((uint32_t)data[i * 4 + 1] << 16) |
               ((uint32_t)data[i * 4 + 2] << 8) |
               ((uint32_t)data[i * 4 + 3]);
    }
    for (i = 16; i < 64; ++i) {
        m[i] = MB__SIG1(m[i - 2]) + m[i - 7] + MB__SIG0(m[i - 15]) + m[i - 16];
    }

    a = ctx->state[0];
    b = ctx->state[1];
    c = ctx->state[2];
    d = ctx->state[3];
    e = ctx->state[4];
    f = ctx->state[5];
    g = ctx->state[6];
    h = ctx->state[7];

    for (i = 0; i < 64; ++i) {
        t1 = h + MB__EP1(e) + MB__CH(e, f, g) + mb__sha256_k[i] + m[i];
        t2 = MB__EP0(a) + MB__MAJ(a, b, c);
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

static void mb__sha256_init(mb__sha256_ctx *ctx)
{
    ctx->datalen = 0;
    ctx->bitlen = 0;
    ctx->state[0] = 0x6a09e667U;
    ctx->state[1] = 0xbb67ae85U;
    ctx->state[2] = 0x3c6ef372U;
    ctx->state[3] = 0xa54ff53aU;
    ctx->state[4] = 0x510e527fU;
    ctx->state[5] = 0x9b05688cU;
    ctx->state[6] = 0x1f83d9abU;
    ctx->state[7] = 0x5be0cd19U;
}

static void mb__sha256_update(mb__sha256_ctx *ctx, const uint8_t *data, size_t len)
{
    size_t i;

    for (i = 0; i < len; ++i) {
        ctx->data[ctx->datalen] = data[i];
        ctx->datalen++;
        if (ctx->datalen == 64U) {
            mb__sha256_transform(ctx, ctx->data);
            ctx->bitlen += 512U;
            ctx->datalen = 0;
        }
    }
}

static void mb__sha256_final(mb__sha256_ctx *ctx, uint8_t hash[32])
{
    uint32_t i;

    i = ctx->datalen;

    if (ctx->datalen < 56U) {
        ctx->data[i++] = 0x80U;
        while (i < 56U) {
            ctx->data[i++] = 0x00U;
        }
    } else {
        ctx->data[i++] = 0x80U;
        while (i < 64U) {
            ctx->data[i++] = 0x00U;
        }
        mb__sha256_transform(ctx, ctx->data);
        memset(ctx->data, 0, 56U);
    }

    ctx->bitlen += (uint64_t)ctx->datalen * 8U;
    ctx->data[63] = (uint8_t)(ctx->bitlen);
    ctx->data[62] = (uint8_t)(ctx->bitlen >> 8);
    ctx->data[61] = (uint8_t)(ctx->bitlen >> 16);
    ctx->data[60] = (uint8_t)(ctx->bitlen >> 24);
    ctx->data[59] = (uint8_t)(ctx->bitlen >> 32);
    ctx->data[58] = (uint8_t)(ctx->bitlen >> 40);
    ctx->data[57] = (uint8_t)(ctx->bitlen >> 48);
    ctx->data[56] = (uint8_t)(ctx->bitlen >> 56);
    mb__sha256_transform(ctx, ctx->data);

    for (i = 0; i < 4U; ++i) {
        hash[i]      = (uint8_t)((ctx->state[0] >> (24U - i * 8U)) & 0xffU);
        hash[i + 4]  = (uint8_t)((ctx->state[1] >> (24U - i * 8U)) & 0xffU);
        hash[i + 8]  = (uint8_t)((ctx->state[2] >> (24U - i * 8U)) & 0xffU);
        hash[i + 12] = (uint8_t)((ctx->state[3] >> (24U - i * 8U)) & 0xffU);
        hash[i + 16] = (uint8_t)((ctx->state[4] >> (24U - i * 8U)) & 0xffU);
        hash[i + 20] = (uint8_t)((ctx->state[5] >> (24U - i * 8U)) & 0xffU);
        hash[i + 24] = (uint8_t)((ctx->state[6] >> (24U - i * 8U)) & 0xffU);
        hash[i + 28] = (uint8_t)((ctx->state[7] >> (24U - i * 8U)) & 0xffU);
    }
}

int mb_sha256_seed_hex(const char *in, char *out, size_t out_len, size_t out_hex_len)
{
    static const char hex[] = "0123456789abcdef";
    mb__sha256_ctx ctx;
    uint8_t digest[32];
    char fullhex[65];
    size_t i;

    if (!in || !out || out_hex_len == 0 || out_hex_len > 64 || out_len < out_hex_len + 1) {
        return -1;
    }

    mb__sha256_init(&ctx);
    mb__sha256_update(&ctx, (const uint8_t *)in, strlen(in));
    mb__sha256_final(&ctx, digest);

    for (i = 0; i < 32; ++i) {
        fullhex[i * 2] = hex[(digest[i] >> 4) & 0x0f];
        fullhex[i * 2 + 1] = hex[digest[i] & 0x0f];
    }
    fullhex[64] = '\0';

    memcpy(out, fullhex, out_hex_len);
    out[out_hex_len] = '\0';
    return 0;
}

int mb_blockies_init(mb_blockies_t *ctx,
                     const char *seed,
                     int size,
                     uint8_t *image,
                     size_t image_len)
{
    if (!ctx || !seed || !image || size <= 0) {
        return -1;
    }
    if (image_len < (size_t)(size * size)) {
        return -1;
    }

    ctx->seed = seed;
    ctx->size = size;
    ctx->image = image;
    ctx->image_len = image_len;
    ctx->randseed[0] = 0;
    ctx->randseed[1] = 0;
    ctx->randseed[2] = 0;
    ctx->randseed[3] = 0;
    ctx->last_color_mode = MB_COLOR_MODE_COMPAT;
    ctx->fg_adjusted = 0;
    ctx->spot_adjusted = 0;
    return 0;
}

void mb_blockies_seed(mb_blockies_t *ctx)
{
    size_t i;
    const unsigned char *s;

    if (!ctx || !ctx->seed) {
        return;
    }

    ctx->randseed[0] = 0;
    ctx->randseed[1] = 0;
    ctx->randseed[2] = 0;
    ctx->randseed[3] = 0;

    s = (const unsigned char *)ctx->seed;
    for (i = 0; s[i] != '\0'; ++i) {
        uint32_t v = ctx->randseed[i & 3];
        v = (uint32_t)((v << 5) - v + (uint32_t)s[i]);
        ctx->randseed[i & 3] = v;
    }
}

const char *mb_blockies_color_mode_name(mb_color_mode_t color_mode)
{
    return (color_mode == MB_COLOR_MODE_SAFE) ? "safe" : "compat";
}

int mb_normalize_evm_address(const char *in, char *out, size_t out_len)
{
    size_t i;
    size_t src = 0;

    if (!in || !out || out_len < 43) {
        return -1;
    }

    if (in[0] == '0' && (in[1] == 'x' || in[1] == 'X')) {
        src = 2;
    }

    for (i = 0; i < 40; ++i) {
        char ch = in[src + i];
        if (ch == '\0' || !mb__is_hex_digit(ch)) {
            return -1;
        }
    }
    if (in[src + 40] != '\0') {
        return -1;
    }

    out[0] = '0';
    out[1] = 'x';
    for (i = 0; i < 40; ++i) {
        out[2 + i] = mb__hex_to_lower(in[src + i]);
    }
    out[42] = '\0';
    return 0;
}

void mb_blockies_generate_ex(mb_blockies_t *ctx,
                             mb_color_t *bg,
                             mb_color_t *fg,
                             mb_color_t *spot,
                             mb_color_mode_t color_mode)
{
    int x, y;
    int data_width;
    int mirror_width;
    mb_color_t bgv = {0, 0, 0};
    mb_color_t fgv = {0, 0, 0};
    mb_color_t spotv = {0, 0, 0};

    if (!ctx || !ctx->image || ctx->size <= 0) {
        return;
    }

    mb_blockies_seed(ctx);

    ctx->last_color_mode = color_mode;
    ctx->fg_adjusted = 0;
    ctx->spot_adjusted = 0;

    fgv = mb__create_color(ctx);
    bgv = mb__create_color(ctx);
    spotv = mb__create_color(ctx);

    if (color_mode == MB_COLOR_MODE_SAFE) {
        if (mb__needs_contrast_adjust(bgv, fgv)) {
            fgv = mb__adjust_against_bg(bgv, fgv);
            ctx->fg_adjusted = 1;
        }
        if (mb__needs_contrast_adjust(bgv, spotv)) {
            spotv = mb__adjust_against_bg(bgv, spotv);
            ctx->spot_adjusted = 1;
        }
    }

    if (bg) *bg = bgv;
    if (fg) *fg = fgv;
    if (spot) *spot = spotv;

    data_width = (ctx->size + 1) / 2;
    mirror_width = ctx->size - data_width;

    for (y = 0; y < ctx->size; ++y) {
        uint8_t row[64];

        if (ctx->size > (int)(sizeof(row) / sizeof(row[0]))) {
            return;
        }

        for (x = 0; x < data_width; ++x) {
            int v = (int)floor(mb__rand01(ctx) * 2.3);
            if (v < 0) v = 0;
            if (v > 2) v = 2;
            row[x] = (uint8_t)v;
        }
        for (x = 0; x < mirror_width; ++x) {
            row[data_width + x] = row[mirror_width - 1 - x];
        }
        for (x = 0; x < ctx->size; ++x) {
            ctx->image[y * ctx->size + x] = row[x];
        }
    }
}

void mb_blockies_generate(mb_blockies_t *ctx,
                          mb_color_t *bg,
                          mb_color_t *fg,
                          mb_color_t *spot)
{
    mb_blockies_generate_ex(ctx, bg, fg, spot, MB_COLOR_MODE_COMPAT);
}

uint8_t mb_blockies_get(const mb_blockies_t *ctx, int x, int y)
{
    if (!ctx || !ctx->image || x < 0 || y < 0 || x >= ctx->size || y >= ctx->size) {
        return 0;
    }
    return ctx->image[y * ctx->size + x];
}

static void mb__print_spaces(FILE *out, int n)
{
    while (n-- > 0) {
        fputc(' ', out);
    }
}

static mb_color_t mb__pick_color(uint8_t v, mb_color_t bg, mb_color_t fg, mb_color_t spot)
{
    if (v == 1) return fg;
    if (v == 2) return spot;
    return bg;
}

void mb_blockies_print_ansi_truecolor(FILE *out,
                                      const mb_blockies_t *ctx,
                                      mb_color_t bg,
                                      mb_color_t fg,
                                      mb_color_t spot,
                                      int block_width,
                                      int block_height,
                                      int border)
{
    int y, x, ry;
    int total = ctx ? (ctx->size + border * 2) : 0;

    if (!out || !ctx || block_width <= 0 || block_height <= 0 || border < 0) {
        return;
    }

    for (y = 0; y < total; ++y) {
        for (ry = 0; ry < block_height; ++ry) {
            for (x = 0; x < total; ++x) {
                mb_color_t c;
                if (x < border || y < border || x >= border + ctx->size || y >= border + ctx->size) {
                    c = bg;
                } else {
                    uint8_t v = mb_blockies_get(ctx, x - border, y - border);
                    c = mb__pick_color(v, bg, fg, spot);
                }
                fprintf(out, "\x1b[48;2;%u;%u;%um", (unsigned)c.r, (unsigned)c.g, (unsigned)c.b);
                mb__print_spaces(out, block_width);
            }
            fputs("\x1b[0m\n", out);
        }
    }
}

void mb_blockies_print_ansi_256(FILE *out,
                                const mb_blockies_t *ctx,
                                mb_color_t bg,
                                mb_color_t fg,
                                mb_color_t spot,
                                int block_width,
                                int block_height,
                                int border)
{
    int y, x, ry;
    int total = ctx ? (ctx->size + border * 2) : 0;

    if (!out || !ctx || block_width <= 0 || block_height <= 0 || border < 0) {
        return;
    }

    for (y = 0; y < total; ++y) {
        for (ry = 0; ry < block_height; ++ry) {
            for (x = 0; x < total; ++x) {
                mb_color_t c;
                int idx;
                if (x < border || y < border || x >= border + ctx->size || y >= border + ctx->size) {
                    c = bg;
                } else {
                    uint8_t v = mb_blockies_get(ctx, x - border, y - border);
                    c = mb__pick_color(v, bg, fg, spot);
                }
                idx = mb__rgb_to_xterm256(c);
                fprintf(out, "\x1b[48;5;%dm", idx);
                mb__print_spaces(out, block_width);
            }
            fputs("\x1b[0m\n", out);
        }
    }
}

void mb_blockies_print_ascii(FILE *out,
                             const mb_blockies_t *ctx,
                             char bg_ch,
                             char fg_ch,
                             char spot_ch,
                             int block_width,
                             int block_height,
                             int border)
{
    int y, x, ry, i;
    int total = ctx ? (ctx->size + border * 2) : 0;

    if (!out || !ctx || block_width <= 0 || block_height <= 0 || border < 0) {
        return;
    }

    for (y = 0; y < total; ++y) {
        for (ry = 0; ry < block_height; ++ry) {
            for (x = 0; x < total; ++x) {
                char ch;
                if (x < border || y < border || x >= border + ctx->size || y >= border + ctx->size) {
                    ch = bg_ch;
                } else {
                    uint8_t v = mb_blockies_get(ctx, x - border, y - border);
                    ch = (v == 1) ? fg_ch : ((v == 2) ? spot_ch : bg_ch);
                }
                for (i = 0; i < block_width; ++i) {
                    fputc(ch, out);
                }
            }
            fputc('\n', out);
        }
    }
}

void mb_blockies_print_info(FILE *out,
                            const mb_blockies_t *ctx,
                            mb_color_t bg,
                            mb_color_t fg,
                            mb_color_t spot)
{
    if (!out || !ctx) {
        return;
    }

    fprintf(out, "seed: %s\n", ctx->seed ? ctx->seed : "(null)");
    fprintf(out, "size: %d x %d\n", ctx->size, ctx->size);
    fprintf(out, "mode: %s\n", mb_blockies_color_mode_name(ctx->last_color_mode));
    fprintf(out, "fg_adj  : %s\n", ctx->fg_adjusted ? "yes" : "no");
    fprintf(out, "spot_adj: %s\n", ctx->spot_adjusted ? "yes" : "no");
    fprintf(out, "bg  : #%02X%02X%02X\n", bg.r, bg.g, bg.b);
    fprintf(out, "fg  : #%02X%02X%02X\n", fg.r, fg.g, fg.b);
    fprintf(out, "spot: #%02X%02X%02X\n", spot.r, spot.g, spot.b);
}

#ifdef XTERM_ETHEREUM_BLOCKIES_TEST_MAIN

static void mb__usage(const char *argv0)
{
    fprintf(stderr,
            "Usage: %s [options] <seed>\n"
            "\n"
            "--- Options ---\n"
            "layout:\n"
            "    -s <n>      grid size (default: 8)\n"
            "    -w <n>      block width in chars (default: 2)\n"
            "    -h <n>      block height in rows (default: 1)\n"
            "    -b <n>      border blocks (default: 1)\n"
            "color:\n"
            "    -256        render with xterm 256 colors\n"
            "    -ascii      render in monochrome ASCII\n"
            "    -safe       keep pattern but push colors apart if too close\n"
            "seed:\n"
            "    -evm        normalize input as lowercase 0x + 40 hex digits\n"
            "    -sha256     hash seed with SHA-256 and use first 42 hex chars\n"
            "    -sha256=<n> hash seed with SHA-256 and use first <n> hex chars\n"
            "output:\n"
            "    -no-info    suppress seed/color metadata\n"
            "    -help       show this help\n"
            "\n"
            "Examples:\n"
            "  %s example-seed\n"
            "  %s -safe example-seed\n"
            "  %s -256 0x1234567890abcdef1234567890abcdef12345678\n"
            "  %s -evm 5Aaeb6053F3E94C9b9A09f33669435E7Ef1BeAed\n"
            "  %s -sha256 JA1UMW\n"
            "  %s -sha256=64 JA1UMW\n"
            "\n"
            "License:\n"
            "  MIT License\n"
            "  Copyright (c) 2026 Daisuke JA1UMW / CQAKIBA.TOKYO\n",
            argv0, argv0, argv0, argv0, argv0, argv0, argv0);
}

int main(int argc, char **argv)
{
    const char *seed = NULL;
    const char *effective_seed = NULL;
    char evm_seed[43];
    char sha_seed[65];
    int size = 8;
    int block_width = 2;
    int block_height = 1;
    int border = 1;
    int mode_256 = 0;
    int mode_ascii = 0;
    int show_info = 1;
    int evm_normalize = 0;
    int sha256_enable = 0;
    int sha256_len = 42;
    mb_color_mode_t color_mode = MB_COLOR_MODE_COMPAT;
    uint8_t image[64 * 64];
    mb_blockies_t ctx;
    mb_color_t bg, fg, spot;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "-help") == 0) {
            mb__usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-256") == 0) {
            mode_256 = 1;
            mode_ascii = 0;
        } else if (strcmp(argv[i], "-ascii") == 0) {
            mode_256 = 0;
            mode_ascii = 1;
        } else if (strcmp(argv[i], "-safe") == 0) {
            color_mode = MB_COLOR_MODE_SAFE;
        } else if (strcmp(argv[i], "-evm") == 0) {
            evm_normalize = 1;
        } else if (strcmp(argv[i], "-sha256") == 0) {
            sha256_enable = 1;
            sha256_len = 42;
        } else if (strncmp(argv[i], "-sha256=", 8) == 0) {
            sha256_enable = 1;
            sha256_len = atoi(argv[i] + 8);
        } else if (strcmp(argv[i], "-no-info") == 0) {
            show_info = 0;
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            size = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-w") == 0 && i + 1 < argc) {
            block_width = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-h") == 0 && i + 1 < argc) {
            block_height = atoi(argv[++i]);
        } else if (strcmp(argv[i], "-b") == 0 && i + 1 < argc) {
            border = atoi(argv[++i]);
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            mb__usage(argv[0]);
            return 1;
        } else {
            seed = argv[i];
        }
    }

    if (!seed) {
        mb__usage(argv[0]);
        return 1;
    }
    if (size <= 0 || size > 64) {
        fprintf(stderr, "Invalid size: %d (supported: 1..64)\n", size);
        return 1;
    }
    if (block_width <= 0 || block_height <= 0 || border < 0) {
        fprintf(stderr, "Invalid render geometry.\n");
        return 1;
    }
    if (sha256_enable && (sha256_len < 1 || sha256_len > 64)) {
        fprintf(stderr, "Invalid -sha256 length: %d (supported: 1..64)\n", sha256_len);
        return 1;
    }

    effective_seed = seed;

    if (evm_normalize) {
        if (mb_normalize_evm_address(effective_seed, evm_seed, sizeof(evm_seed)) != 0) {
            fprintf(stderr, "Invalid EVM address for -evm: %s\n", effective_seed);
            return 1;
        }
        effective_seed = evm_seed;
    }

    if (sha256_enable) {
        if (mb_sha256_seed_hex(effective_seed, sha_seed, sizeof(sha_seed), (size_t)sha256_len) != 0) {
            fprintf(stderr, "Failed to build SHA-256 seed.\n");
            return 1;
        }
        effective_seed = sha_seed;
    }

    if (mb_blockies_init(&ctx, effective_seed, size, image, sizeof(image)) != 0) {
        fprintf(stderr, "mb_blockies_init() failed\n");
        return 1;
    }

    mb_blockies_generate_ex(&ctx, &bg, &fg, &spot, color_mode);

    if (show_info) {
        if (strcmp(seed, effective_seed) != 0) {
            fprintf(stdout, "input: %s\n", seed);
            fprintf(stdout, "normalized_seed: %s\n", effective_seed);
        }
        mb_blockies_print_info(stdout, &ctx, bg, fg, spot);
        fputc('\n', stdout);
    }

    if (mode_ascii) {
        mb_blockies_print_ascii(stdout, &ctx, '.', '#', '*', block_width, block_height, border);
    } else if (mode_256) {
        mb_blockies_print_ansi_256(stdout, &ctx, bg, fg, spot, block_width, block_height, border);
    } else {
        mb_blockies_print_ansi_truecolor(stdout, &ctx, bg, fg, spot, block_width, block_height, border);
    }

    return 0;
}

#endif /* XTERM_ETHEREUM_BLOCKIES_TEST_MAIN */

#endif /* XTERM_ETHEREUM_BLOCKIES_IMPLEMENTATION */
