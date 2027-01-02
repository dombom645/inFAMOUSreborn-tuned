/* snd_kern.h -- local, handwritten: the small loops that the four sound programs share (42f7 compressed music and voices, 4437 voices, 542e,
 * 68fb): the same code at other addresses, called for every block of every voice. The lifted versions leave and re-enter their C function on
 * every round (`bi r32`, r32 = loop or return) with some 40 registers written back each time. Each native takes exactly the cases it can do to
 * the last bit and returns 0 for the rest (nothing touched, the original runs).
 * SND_KERN=0 off, 1 (default) on, 2 on with rubbish in the registers a callee may leave behind (test: does a caller rely on them?).
 * SND_KERN_FUZZ=<n>: at the first call of each, n random inputs through both versions, local store and results compared, both timed. */
#pragma once
#include <immintrin.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spu_native.h"
#define SK_I static inline __attribute__((always_inline))
static int s_sk_mode = -1; static unsigned s_sk_bits = 31;   /* SND_KERN_BITS: which ones (1 << SK_...) */
 static long s_sk_fuzz; static SPU_THREAD_LOCAL int t_sk_busy;
static __attribute__((noinline, cold)) int sk_init(void)
{
    const char* e = getenv("SND_KERN"); const char* f = getenv("SND_KERN_FUZZ"); s_sk_fuzz = f ? atol(f) : 0; const char* b = getenv("SND_KERN_BITS"); if (b && *b) s_sk_bits = (unsigned)strtoul(b, 0, 16);
    extern int g_spu_xfloat; const int m = !g_spu_xfloat ? 0 : e && *e ? atoi(e) : 1;
    return s_sk_mode = m;
}
SK_I int sk_on(void) { const int m = __builtin_expect(s_sk_mode < 0, 0) ? sk_init() : s_sk_mode; return m && !t_sk_busy && !(g_lab_sw & 16) ? m : 0; }
SK_I uint32_t sk_g(const spu_context* c, int r) { return c->gpr[r]._u32[0]; }
SK_I float sk_f(const spu_context* c, int r) { return c->gpr[r]._f32[0]; }
SK_I uint32_t sk_w(const uint8_t* ls, uint32_t a) { uint32_t v; memcpy(&v, ls + a, 4); return __builtin_bswap32(v); }
SK_I void sk_ww(uint8_t* ls, uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(ls + a, &v, 4); }
SK_I u128 sk_splat(uint32_t v) { u128 r; for (int i = 0; i < 4; i++) r._u32[i] = v; return r; }
SK_I int sk_hit(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) { return a < b + bn && b < a + an; }   /* [a, a+an) meets [b, b+bn) */
SK_I __m256 sk_be(__m256 v) { return _mm256_castsi256_ps(_mm256_shuffle_epi8(_mm256_castps_si256(v), _mm256_setr_epi8(3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12))); }
SK_I __m256 sk_xf(__m256 v)   /* spu__xfq: exponent 255 = the largest number */
{
    return _mm256_castsi256_ps(_mm256_min_epu32(_mm256_min_epi32(_mm256_castps_si256(v), _mm256_set1_epi32(0x7F7FFFFF)), _mm256_set1_epi32((int)0xFF7FFFFFu)));
}
SK_I __m256 sk_ld2(const uint8_t* a, const uint8_t* b) { return _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_loadu_ps((const float*)a)), _mm_loadu_ps((const float*)b), 1); }

/* ---- pitch change (42f7 BF80, 4437 D880, 542e 13480): r7 samples to r6, from r5 - 12 at position r4 + i * r3, 4-point filter with 256
 * positions between two samples (table k). Returns the fraction at the end. ---- */
static float s_sk_coef[256][4] __attribute__((aligned(32))); static volatile int s_sk_coef_ok;
static __attribute__((noinline, cold)) void sk_coef(const uint8_t* ls, uint32_t at)
{
    for (int i = 0; i < 1024; i++) { const uint32_t v = sk_w(ls, at + 4u * (uint32_t)i); memcpy(&s_sk_coef[i >> 2][i & 3], &v, 4); }
    __atomic_store_n(&s_sk_coef_ok, 1, __ATOMIC_RELEASE);
}
static __attribute__((noinline)) int sk_resample(spu_context* ctx, uint32_t k)
{
    uint8_t* const ls = ctx->ls;
    const uint32_t n = sk_g(ctx, 7), dst = sk_g(ctx, 6), src = sk_g(ctx, 5) - 12u; const float st = sk_f(ctx, 3), ph = sk_f(ctx, 4);
    if (!n || (n & 7) || n > 0x4000u || (dst & 15) || (src & 3) || dst >= SPU_LS_SIZE || dst + 4 * n > SPU_LS_SIZE || src >= SPU_LS_SIZE) return 0;
    if (!(st >= 0.0f && st < 4096.0f && ph >= 0.0f && ph < 65536.0f)) return 0;
    const float end = ph + st * (float)(n + 8u); if (!(end < 65536.0f)) return 0;
    const uint32_t span = 4u * ((uint32_t)end + 8u); if (src + span > SPU_LS_SIZE || sk_hit(src, span, dst, 4 * n)) return 0;
    if (__builtin_expect(!__atomic_load_n(&s_sk_coef_ok, __ATOMIC_ACQUIRE), 0)) sk_coef(ls, k);
    const uint8_t* const s = ls + src; float* d = (float*)(ls + dst);
    const __m128 st4 = _mm_mul_ps(_mm_set1_ps(4.0f), _mm_set1_ps(st));
    __m128 p = _mm_fmadd_ps(_mm_setr_ps(0.0f, 1.0f, 2.0f, 3.0f), _mm_set1_ps(st), _mm_set1_ps(ph));
    for (uint32_t i = 0; i < n; i += 8, d += 8) {
        const __m128 q = _mm_add_ps(st4, p);
        const __m256i at = _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_insertf128_ps(_mm256_castps128_ps256(p), q, 1), _mm256_set1_ps(4096.0f)));   /* exact: a power of 2 */
        uint32_t w[8] __attribute__((aligned(32))), c[8] __attribute__((aligned(32)));
        _mm256_store_si256((__m256i*)w, _mm256_srli_epi32(at, 12)); _mm256_store_si256((__m256i*)c, _mm256_and_si256(_mm256_srli_epi32(at, 4), _mm256_set1_epi32(255)));
        __m256 m[4];
        for (int j = 0; j < 4; j++) {
            const __m256 x = sk_xf(sk_be(sk_ld2(s + 4 * w[j], s + 4 * w[j + 4])));
            m[j] = _mm256_mul_ps(x, _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_load_ps(s_sk_coef[c[j]])), _mm_load_ps(s_sk_coef[c[j + 4]]), 1));
        }
#define SK_UP(a, b) _mm256_add_ps(_mm256_castpd_ps(_mm256_unpacklo_pd(_mm256_castps_pd(a), _mm256_castps_pd(b))), _mm256_castpd_ps(_mm256_unpackhi_pd(_mm256_castps_pd(a), _mm256_castps_pd(b))))
        const __m256 u = sk_xf(SK_UP(m[0], m[1])), v = sk_xf(SK_UP(m[2], m[3]));   /* (0 + 2, 1 + 3) of each */
#undef SK_UP
        _mm256_storeu_ps(d, sk_be(_mm256_hadd_ps(u, v)));                          /* (0 + 2) + (1 + 3) */
        p = _mm_add_ps(st4, q);
    }
    const u128 a = spu_fma(sk_splat(sk_g(ctx, 3)), spu_cuflt(ctx->gpr[7], 155), sk_splat(sk_g(ctx, 4)));
    ctx->gpr[3] = spu_fs(a, spu_cuflt(spu_cfltu(a, 173), 155));
    return 1;
}

/* ---- one voice into one channel (42f7 CB80, 4437 DE80, 542e 12900): r4[i] += r3[i] * (r6 + i * r7), r5 samples, 16 at a time; returns the volume it ended at ---- */
static __attribute__((noinline)) int sk_mix1(spu_context* ctx, uint32_t k)
{
    (void)k; uint8_t* const ls = ctx->ls;
    const uint32_t in = sk_g(ctx, 3), out = sk_g(ctx, 4), n = sk_g(ctx, 5); const float g = sk_f(ctx, 6), st = sk_f(ctx, 7);
    if (!in || !out || ((in | out | n) & 15) || !n || n > 0x8000u || in + 4 * n > SPU_LS_SIZE || out + 4 * n > SPU_LS_SIZE || in >= SPU_LS_SIZE || out >= SPU_LS_SIZE) return 0;
    if (g == 0.0f && st == 0.0f) return 0;
    if (!(fabsf(g) < 1e15f && fabsf(st) < 1e9f) || (in != out && sk_hit(in, 4 * n, out, 4 * n))) return 0;
    const __m256 S = _mm256_set1_ps(st), G = _mm256_set1_ps(g), s16 = _mm256_mul_ps(_mm256_set1_ps(16.0f), S);
    __m256 a = _mm256_fmadd_ps(_mm256_setr_ps(0, 1, 2, 3, 4, 5, 6, 7), S, G), b = _mm256_fmadd_ps(_mm256_setr_ps(8, 9, 10, 11, 12, 13, 14, 15), S, G);
    const float* x = (const float*)(ls + in); float* y = (float*)(ls + out);
    for (uint32_t i = 0; i < n; i += 16, x += 16, y += 16) {
        const __m256 x0 = sk_xf(sk_be(_mm256_loadu_ps(x))), x1 = sk_xf(sk_be(_mm256_loadu_ps(x + 8)));
        const __m256 y0 = sk_xf(sk_be(_mm256_loadu_ps(y))), y1 = sk_xf(sk_be(_mm256_loadu_ps(y + 8)));
        _mm256_storeu_ps(y, sk_be(_mm256_fmadd_ps(x0, a, y0))); _mm256_storeu_ps(y + 8, sk_be(_mm256_fmadd_ps(x1, b, y1)));
        a = _mm256_add_ps(a, s16); b = _mm256_add_ps(b, s16);
    }
    _mm_storeu_ps((float*)&ctx->gpr[3], _mm256_castps256_ps128(a));
    return 1;
}

/* ---- four channels side by side <-> frames of four; r9: distance of the frames = 16 << r9 ---- */
typedef __m128i sk_q; typedef __m256i sk_y;
SK_I void sk_t4q(sk_q a, sk_q b, sk_q c, sk_q d, sk_q* f)
{
    const sk_q t0 = _mm_unpacklo_epi32(a, b), t1 = _mm_unpackhi_epi32(a, b), t2 = _mm_unpacklo_epi32(c, d), t3 = _mm_unpackhi_epi32(c, d);
    f[0] = _mm_unpacklo_epi64(t0, t2); f[1] = _mm_unpackhi_epi64(t0, t2); f[2] = _mm_unpacklo_epi64(t1, t3); f[3] = _mm_unpackhi_epi64(t1, t3);
}
SK_I void sk_t4y(sk_y a, sk_y b, sk_y c, sk_y d, sk_y* f)
{
    const sk_y t0 = _mm256_unpacklo_epi32(a, b), t1 = _mm256_unpackhi_epi32(a, b), t2 = _mm256_unpacklo_epi32(c, d), t3 = _mm256_unpackhi_epi32(c, d);
    f[0] = _mm256_unpacklo_epi64(t0, t2); f[1] = _mm256_unpackhi_epi64(t0, t2); f[2] = _mm256_unpacklo_epi64(t1, t3); f[3] = _mm256_unpackhi_epi64(t1, t3);
}
/* 42f7 CD00, 4437 14080, 542e 13F80, 68fb A800: r3..r6 (0 = silence, at k) -> frames at r7, r8 samples */
static __attribute__((noinline)) int sk_inter(spu_context* ctx, uint32_t k)
{
    uint8_t* const ls = ctx->ls; const uint32_t out = sk_g(ctx, 7), n = sk_g(ctx, 8) & ~3u, S = 16u << (sk_g(ctx, 9) & 7u);
    if (!n || n > 0x4000u || (out & 15) || out >= SPU_LS_SIZE || out + S * n > SPU_LS_SIZE || sk_hit(k, 16, out, S * n)) return 0;
    uint8_t zero[32] __attribute__((aligned(32))); memcpy(zero, ls + k, 16); memcpy(zero + 16, ls + k, 16);
    const uint8_t* p[4]; uint32_t st[4];
    for (int c = 0; c < 4; c++) {
        const uint32_t a = sk_g(ctx, 3 + c);
        if (!a) { p[c] = zero; st[c] = 0; continue; }
        if ((a & 15) || a >= SPU_LS_SIZE || a + 4 * n > SPU_LS_SIZE || sk_hit(a, 4 * n, out, S * n)) return 0;
        p[c] = ls + a; st[c] = 1;
    }
    uint8_t* o = ls + out; uint32_t i = 0;
    for (; i + 8 <= n; i += 8, o += 8 * S) {
#define SK_L(c) _mm256_loadu_si256((const __m256i*)(p[c] + 4 * i * st[c]))
        sk_y f[4]; sk_t4y(SK_L(0), SK_L(1), SK_L(2), SK_L(3), f);
#undef SK_L
        if (S == 16) {
            _mm256_storeu_si256((__m256i*)o, _mm256_permute2x128_si256(f[0], f[1], 0x20)); _mm256_storeu_si256((__m256i*)(o + 32), _mm256_permute2x128_si256(f[2], f[3], 0x20));
            _mm256_storeu_si256((__m256i*)(o + 64), _mm256_permute2x128_si256(f[0], f[1], 0x31)); _mm256_storeu_si256((__m256i*)(o + 96), _mm256_permute2x128_si256(f[2], f[3], 0x31));
        } else for (uint32_t j = 0; j < 4; j++) { _mm_storeu_si128((__m128i*)(o + j * S), _mm256_castsi256_si128(f[j])); _mm_storeu_si128((__m128i*)(o + (4 + j) * S), _mm256_extracti128_si256(f[j], 1)); }
    }
    if (i < n) {
#define SK_L(c) _mm_loadu_si128((const __m128i*)(p[c] + 4 * i * st[c]))
        sk_q f[4]; sk_t4q(SK_L(0), SK_L(1), SK_L(2), SK_L(3), f);
#undef SK_L
        for (uint32_t j = 0; j < 4; j++) _mm_storeu_si128((__m128i*)(o + j * S), f[j]);
    }
    return 1;
}
/* 42f7 CE00, 4437 14180, 542e 14080, 68fb A900: frames at r3 -> r4..r7 (0 = not wanted: all to the 16 bytes at k), r8 samples */
static __attribute__((noinline)) int sk_deint(spu_context* ctx, uint32_t k)
{
    uint8_t* const ls = ctx->ls; const uint32_t in = sk_g(ctx, 3), n = sk_g(ctx, 8) & ~3u, S = 16u << (sk_g(ctx, 9) & 7u);
    if (!n || n > 0x4000u || (in & 15) || in >= SPU_LS_SIZE || in + S * n > SPU_LS_SIZE || sk_hit(k, 16, in, S * n)) return 0;
    uint8_t bin[32] __attribute__((aligned(32))); uint8_t* p[4]; uint32_t st[4], a[4]; int last = -1;
    static const int order[4] = { 0, 2, 1, 3 };                                    /* as the original writes them: the last one stays in the bin */
    for (int c = 0; c < 4; c++) {
        a[c] = sk_g(ctx, 4 + c);
        if (!a[c]) { p[c] = bin; st[c] = 0; continue; }
        if ((a[c] & 15) || a[c] >= SPU_LS_SIZE || a[c] + 4 * n > SPU_LS_SIZE || sk_hit(a[c], 4 * n, in, S * n) || sk_hit(a[c], 4 * n, k, 16)) return 0;
        for (int b = 0; b < c; b++) if (a[b] && sk_hit(a[c], 4 * n, a[b], 4 * n)) return 0;
        p[c] = ls + a[c]; st[c] = 1;
    }
    for (int q = 0; q < 4; q++) if (!st[order[q]]) last = order[q];
    const uint8_t* s = ls + in; uint32_t i = 0;
    for (; i + 8 <= n; i += 8, s += 8 * S) {
#define SK_L(j) _mm256_inserti128_si256(_mm256_castsi128_si256(_mm_loadu_si128((const __m128i*)(s + (j) * S))), _mm_loadu_si128((const __m128i*)(s + (4 + (j)) * S)), 1)
        sk_y f[4]; sk_t4y(SK_L(0), SK_L(1), SK_L(2), SK_L(3), f);
#undef SK_L
        for (int c = 0; c < 4; c++) if (st[c]) _mm256_storeu_si256((__m256i*)(p[c] + 4 * i), f[c]);
    }
    for (; i < n; i += 4, s += 4 * S) {
#define SK_L(j) _mm_loadu_si128((const __m128i*)(s + (j) * S))
        sk_q f[4]; sk_t4q(SK_L(0), SK_L(1), SK_L(2), SK_L(3), f);
#undef SK_L
        for (int c = 0; c < 4; c++) if (st[c]) _mm_storeu_si128((__m128i*)(p[c] + 4 * i), f[c]);
    }
    if (last >= 0) { const uint8_t* z = ls + in + S * (n - 4); uint8_t t[16]; for (uint32_t j = 0; j < 4; j++) memcpy(t + 4 * j, z + j * S + 4u * (uint32_t)last, 4); memcpy(ls + k, t, 16); }
    return 1;
}

/* ---- is block r4 in the small cache at r3 (42f7 ECA0, 4437 10350, 542e 15F20, 68fb 6AA0)? r5: where its number goes (-1 = no); returns its
 * place in local store or 0. Keys from +40, how many at +10, end of the blocks at +3C, log2 of their size at +20 ---- */
static __attribute__((noinline)) int sk_find(spu_context* ctx, uint32_t k)
{
    (void)k; uint8_t* const ls = ctx->ls; const uint32_t o = sk_g(ctx, 3), key = sk_g(ctx, 4), at = sk_g(ctx, 5);
    if (((o | at) & 3) || o >= SPU_LS_SIZE - 0x4000u || at >= SPU_LS_SIZE) return 0;
    const uint32_t n = sk_w(ls, o + 0x10); if (n > 0x0F00u || sk_hit(at, 4, o, 0x40 + 4 * n)) return 0;
    const __m256i q = _mm256_set1_epi32((int)__builtin_bswap32(key)); const uint8_t* t = ls + o + 0x40; uint32_t i = 0, f = ~0u;
    for (; i < n; i += 8) {
        uint32_t m = (uint32_t)_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpeq_epi32(_mm256_loadu_si256((const __m256i*)(t + 4 * i)), q)));
        if (n - i < 8) m &= (1u << (n - i)) - 1u;
        if (m) { f = i + (uint32_t)__builtin_ctz(m); break; }
    }
    sk_ww(ls, at, f);
    uint32_t r = 0; if (f != ~0u) { const uint32_t sh = sk_w(ls, o + 0x20) & 63u; r = sk_w(ls, o + 0x3C) - (sh > 31 ? 0u : (f + 1u) << sh); }
    ctx->gpr[3] = spu_make_preferred_u32(r);
    return 1;
}

/* ---- test ---- */
enum { SK_RES = 0, SK_MIX1, SK_INTER, SK_DEINT, SK_FIND };
#define SK_KEEP3(k) ((k) == SK_RES || (k) == SK_FIND || (k) == SK_MIX1)   /* these return something */
static uint64_t s_sk_seed = 88172645463325252ull;
static uint32_t sk_rnd(void) { s_sk_seed ^= s_sk_seed << 13; s_sk_seed ^= s_sk_seed >> 7; s_sk_seed ^= s_sk_seed << 17; return (uint32_t)(s_sk_seed >> 16); }
static uint32_t sk_rndf(int wild)
{
    const uint32_t r = sk_rnd(); float f = (float)((int32_t)r) * (1.0f / 2147483648.0f); uint32_t v; if (wild && !(r & 7)) return sk_rnd(); if (!(r & 63)) return r & 64 ? 0x80000000u : 0;
    memcpy(&v, &f, 4); return v;
}
static __attribute__((noinline, cold)) void sk_fuzz(spu_context* ctx, void (*self)(spu_context*), int (*nat)(spu_context*, uint32_t), uint32_t k, int kind, const char* name)
{
    static uint8_t s0[SPU_LS_SIZE], s1[SPU_LS_SIZE], s2[SPU_LS_SIZE]; static u128 g0[128], g1[128], g2[128];

    memcpy(s0, ctx->ls, SPU_LS_SIZE); memcpy(g0, ctx->gpr, sizeof g0); const uint32_t pc0 = ctx->pc; const uint32_t link = 0x3FFF0u;
    long bad = 0, done = 0, no = 0; unsigned long long to = 0, tn = 0;
    for (long t = 0; t < s_sk_fuzz; t++) {
        const int wild = (t & 7) == 7; memcpy(s1, s0, SPU_LS_SIZE); memcpy(g1, g0, sizeof g0);
        for (uint32_t a = 0x20000; a < 0x3C000; a += 4) sk_ww(s1, a, sk_rndf(wild));
#define R(r, v) do { for (int l_ = 1; l_ < 4; l_++) g1[r]._u32[l_] = sk_rnd(); g1[r]._u32[0] = (v); } while (0)
        const uint32_t inp = 0x20000u + 16u * (sk_rnd() % 64), outp = 0x30000u + 16u * (sk_rnd() % 64); float f; uint32_t u;
        for (int r = 2; r < 80; r++) R(r, sk_rnd());
        R(0, link);
        if (kind == SK_RES) {
            f = (float)(sk_rnd() % 65536) / 65536.0f * (t & 1 ? 1.0f : 4.0f); if (!(t % 13)) f = 1.0f; if (!(t % 17)) f = 0.0f; memcpy(&u, &f, 4); R(3, u);
            f = (float)(sk_rnd() % 65536) / 65536.0f * (t & 2 ? 1.0f : 30.0f); memcpy(&u, &f, 4); R(4, u);
            R(5, inp + 4u * (sk_rnd() % 4)); R(6, outp); R(7, 8u * (1 + sk_rnd() % 32)); if (!(t % 50)) R(6, inp + 64);
        } else if (kind == SK_MIX1) {
            R(3, inp); R(4, t % 20 ? outp : inp); R(5, 16u * (1 + sk_rnd() % 16)); R(6, sk_rndf(wild)); f = (float)((int)(sk_rnd() % 2001) - 1000) * 1e-5f; memcpy(&u, &f, 4); R(7, t % 5 ? u : 0);
            if (!(t % 31)) { R(6, 0); R(7, 0); } if (!(t % 37)) R(3, 0); if (!(t % 41)) R(4, inp + 32);
        } else if (kind == SK_INTER || kind == SK_DEINT) {
            const int i0 = kind == SK_INTER ? 3 : 4; const uint32_t n = 1 + sk_rnd() % 300;
            for (int c = 0; c < 4; c++) { const uint32_t a = (kind == SK_INTER ? 0x20000u : 0x30000u) + 0x800u * (uint32_t)c; R(i0 + c, sk_rnd() % 4 ? a : 0); }
            if (kind == SK_INTER) R(7, outp); else R(3, inp);
            R(8, n); R(9, sk_rnd() % 3); if (!(t % 29)) R(i0, (kind == SK_INTER ? outp : inp) + 32);
        } else {
            const uint32_t o = 0x20000u + 4u * (sk_rnd() % 64), n = sk_rnd() % 70; for (uint32_t i = 0; i < 80; i++) sk_ww(s1, o + 0x40 + 4 * i, 0x1000u + sk_rnd() % 100);
            sk_ww(s1, o + 0x10, n); sk_ww(s1, o + 0x20, t % 9 ? 7 + sk_rnd() % 4 : sk_rnd() % 70); sk_ww(s1, o + 0x3C, 0x28000u); R(3, o); R(4, 0x1000u + sk_rnd() % 100); R(5, 0x31000u + 4u * (sk_rnd() % 16));
        }
#undef R
        memcpy(ctx->ls, s1, SPU_LS_SIZE); memcpy(ctx->gpr, g1, sizeof g1); t_sk_busy = 1; const unsigned long long c0 = __rdtsc();
        ctx->host_depth++; self(ctx); spu_drain_call(ctx, link); ctx->host_depth--; const unsigned long long c1 = __rdtsc(); t_sk_busy = 0;
        memcpy(s2, ctx->ls, SPU_LS_SIZE); memcpy(g2, ctx->gpr, sizeof g2);
        memcpy(ctx->ls, s1, SPU_LS_SIZE); memcpy(ctx->gpr, g1, sizeof g1); const unsigned long long c2 = __rdtsc();
        const int ok = nat(ctx, k); const unsigned long long c3 = __rdtsc();
        if (!ok) { no++; if (memcmp(ctx->ls, s1, SPU_LS_SIZE) || memcmp(ctx->gpr, g1, sizeof g1)) { bad++; fprintf(stderr, "[SNDFUZZ] %s: declined but touched something (test %ld)\n", name, t); } continue; }
        done++; to += c1 - c0; tn += c3 - c2;
        int d = memcmp(ctx->ls, s2, SPU_LS_SIZE) != 0;
        if (SK_KEEP3(kind) && ctx->gpr[3]._u32[0] != g2[3]._u32[0]) d |= 2;
        if (memcmp(ctx->gpr + 80, g2 + 80, 48 * 16) || memcmp(ctx->gpr, g2, 32)) d |= 4;
        if (d && bad++ < 8) { uint32_t a = 0; while (a < SPU_LS_SIZE && ctx->ls[a] == s2[a]) a++; fprintf(stderr, "[SNDFUZZ] %s test %ld differs (%d): first at %05X: %08X, original %08X; r3 %08X / %08X; r3..r9 %08X %08X %08X %08X %08X %08X %08X\n", name, t, d, a & ~3u, a < SPU_LS_SIZE ? sk_w(ctx->ls, a & ~3u) : 0, a < SPU_LS_SIZE ? sk_w(s2, a & ~3u) : 0,
            ctx->gpr[3]._u32[0], g2[3]._u32[0], g1[3]._u32[0], g1[4]._u32[0], g1[5]._u32[0], g1[6]._u32[0], g1[7]._u32[0], g1[8]._u32[0], g1[9]._u32[0]); }
    }
    memcpy(ctx->ls, s0, SPU_LS_SIZE); memcpy(ctx->gpr, g0, sizeof g0); ctx->pc = pc0;
    fprintf(stderr, "[SNDFUZZ] %s: %ld tests, %ld done by the new one, %ld left to the original, %ld DIFFERENT; %.0f -> %.0f cycles each\n", name, s_sk_fuzz, done, no, bad, done ? (double)to / done : 0, done ? (double)tn / done : 0);
}
static __attribute__((noinline, cold)) void sk_rubbish(spu_context* ctx, int keep3) { for (int r = keep3 ? 4 : 2; r < 80; r++) for (int l = 0; l < 4; l++) ctx->gpr[r]._u32[l] = 0xA5A5A5A5u; if (keep3) for (int l = 0; l < 4; l++) ctx->gpr[2]._u32[l] = 0xA5A5A5A5u; }
#define SK_HOOK(ctx, SELF, NAT, K, KIND) do { const int m_ = sk_on(); if (m_ && ((s_sk_bits >> (KIND)) & 1)) {                                                             \
        static volatile long f_; if (__builtin_expect(s_sk_fuzz != 0, 0) && !__atomic_fetch_add(&f_, 1, __ATOMIC_RELAXED)) sk_fuzz((ctx), SELF, NAT, (K), (KIND), #SELF); \
        if (NAT((ctx), (K))) { if (__builtin_expect(m_ == 2, 0)) sk_rubbish((ctx), SK_KEEP3(KIND)); SPU_RET(ctx); } } } while (0)
