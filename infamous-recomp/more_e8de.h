/* local (2026-12-30): what a material sets anew for each of its draws (0x63D8, w6's command writer), by hand.
 *
 * L = G + 768. L + 360: how many steps, L + 364: the kind of each; their values stand one behind the other in the object,
 * from O + 4 + 44 * L[348] + 4 * L[352]. L + 328 .. 344: texture units or constant registers, negative: not used.
 *   4   another texture of the material, one value: which; left out when it is the one set last (S)
 *   5   the picture of a texture that holds a x b of them: its place (u, v), from the draw's own number (byte 1 of word 0)
 *   6   three colours of the tile's record, each times a value of the object, added, between 0 and 1
 *   10  three textures of the object (its three states: byte 7 of the draw's record says 0, 4 or 8)
 * The other kinds are rare: a list with one of them goes to the lifted code (e8_more_ok). */
#pragma once
D4_INL int e8_more_ok(const uint8_t* ls, uint32_t G)
{
    const uint32_t n = d4_r32(ls + G + 1128); if (n > 8) return 0;
    for (uint32_t i = 0; i < n; i++) { const uint32_t k = d4_r32(ls + G + 1132 + 4 * i); if (k <= 10 && !(0x470u >> k & 1)) return 0; }
    return 1;
}
/* 0x5628: texture `unit`, 40 bytes of its description */
D4_INL void e8_texture(spu_context* ctx, u128 vB, u128 vsp, uint32_t unit, uint32_t src)
{
    const uint32_t P = e8_space(ctx, vB, spu_ai(vsp, -768 - 80), 60, 0x5848);
    if (__builtin_expect(!P, 0)) return;
    uint8_t* const ls = ctx->ls; const uint8_t* const e = ls + (src & SPU_LS_MASK & ~3u); uint8_t* const p = ls + (P & SPU_LS_MASK & ~3u);
    const __m256i a = _mm256_loadu_si256((const __m256i*)e); uint32_t b[3]; memcpy(b, e + 32, 12);
    e8_w32(p, (unit * 32 + 6656) | 0x200000u); _mm256_storeu_si256((__m256i*)(p + 4), a);
    e8_w32(p + 36, (unit * 4 + 6208) | 0x40000u); memcpy(p + 40, &b[0], 4);
    e8_w32(p + 44, (unit * 4 + 2816) | 0x40000u); memcpy(p + 48, &b[1], 4);
    e8_w32(p + 52, (unit * 4 + 7424) | 0x40000u); memcpy(p + 56, &b[2], 4);
    e8_w32(ls + vB._u32[0] + 8, P + 60);
}
D4_INL void e8_constant(spu_context* ctx, u128 vB, u128 vsp, uint32_t reg, u128 v, uint32_t ret)
{
    const uint32_t P = e8_space(ctx, vB, spu_ai(vsp, -768), 24, ret);
    if (__builtin_expect(!P, 0)) return;
    uint8_t* const p = ctx->ls + (P & SPU_LS_MASK & ~3u);
    e8_w32(p, 0x141EFCu); e8_w32(p + 4, reg); d4_wq(p + 8, _mm_loadu_si128((const __m128i*)&v));
    e8_w32(ctx->ls + vB._u32[0] + 8, P + 24);
}
D4_INL u128 e8_u4(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { u128 v; v._u32[0] = a; v._u32[1] = b; v._u32[2] = c; v._u32[3] = d; return v; }
/* a byte colour as -2 .. 2, the fourth lane 0 */
D4_INL u128 e8_colour(const uint8_t* c) { u128 v = spu_fms(spu_fm(spu_cuflt(e8_u4(c[0], c[1], c[2], c[2]), 155), e8_v(0x3B808080)), e8_v(0x40800000), e8_v(0x40000000)); v._u32[3] = 0; return v; }

static __attribute__((noinline)) void e8_more3(spu_context* ctx, u128 vG, u128 vO, uint32_t D, u128 vT, u128 vR, u128 vB, u128 vsp)
{
    uint8_t* ls = ctx->ls; uint8_t* const spu_rc_ls = ls; const uint32_t G = vG._u32[0], L = G + 768, O = vO._u32[0], T = vT._u32[0], S = vR._u32[0] + 21696;
    const uint32_t frame = ls[D + 1], state = ls[D + 7] & 15, n = d4_r32(ls + L + 360);
    uint32_t A = O + 4 + 44 * d4_r32(ls + L + 348) + 4 * d4_r32(ls + L + 352);
    spu_ls_write128(ctx, vsp._u32[0] + 16, spu_link(0xFFA8)); ctx->host_depth++;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t* const a = ls + (A & SPU_LS_MASK);
        switch (d4_r32(ls + L + 364 + 4 * i)) {
        case 4: {
            const uint32_t which = d4_r32(a), unit = d4_r32(ls + L + 332); A += 4;
            if ((int32_t)unit < 0 || d4_r32(ls + S) == which) break;
            e8_w32(ls + S, which);
            e8_texture(ctx, vB, vsp, unit, G + 476 + 44 * which);
            break; }
        case 5: {
            const uint32_t wide = d4_r32(a), high = d4_r32(a + 4), reg = d4_r32(ls + L + 336); A += 8;
            if ((int32_t)reg < 0) break;
            const int32_t all = (int32_t)(wide * high);
            if (__builtin_expect(!all, 0)) {   /* the original stops here as well (heqi at 0x7098) */
                extern void spu_halt(spu_context*); fprintf(stderr, "[spu] HALT-ASSERT heqi pc=0x07098 img=%d%c", ctx->image_id, 10);
                ctx->gpr[1] = spu_ai(vsp, -768); ctx->status = SPU_STATUS_STOPPED_BY_HALT; spu_halt(ctx); return;
            }
            const int32_t at = (int32_t)frame % all, x = at % (int32_t)wide, y = at / (int32_t)wide;
            const u128 d = spu_csflt(e8_u4(wide, high, high, high), 155), m = spu_csflt(e8_u4((uint32_t)x, (uint32_t)y, (uint32_t)y, (uint32_t)y), 155);
            const u128 r = spu_fi(d, spu_frest(d)), q = spu_fm(m, r);
            e8_constant(ctx, vB, vsp, reg, spu_fma(spu_fnms(q, d, m), r, q), 0x8050);
            break; }
        case 6: {
            const uint32_t reg = d4_r32(ls + L + 340); A += 12;
            if ((int32_t)reg < 0) break;
            u128 k[3]; for (int j = 0; j < 3; j++) { const uint32_t w = d4_r32(a + 4 * j); k[j] = e8_u4(w, w, w, w); }
            const uint8_t* const t = ls + T;
            const u128 s = spu_fma(k[2], e8_colour(t + 20), spu_fma(k[1], e8_colour(t + 16), spu_fm(k[0], e8_colour(t + 12))));
            const u128 one = e8_v(0x3F800000), lo = spu_selb(s, one, spu_fcgt(s, one)), zero = e8_v(0);
            e8_constant(ctx, vB, vsp, reg, spu_selb(zero, lo, spu_fcgt(lo, zero)), 0x7F28);
            break; }
        case 10: {
            const uint32_t base = O + 4 + 44 * (d4_r32(a) + (state == 8 ? 6 : state == 4 ? 3 : 0)); A += 4;
            if ((int32_t)d4_r32(ls + L + 328) < 0) break;
            e8_texture(ctx, vB, vsp, d4_r32(ls + L + 328), base);
            e8_texture(ctx, vB, vsp, d4_r32(ls + L + 332), base + 44);
            e8_texture(ctx, vB, vsp, d4_r32(ls + L + 344), base + 88);
            break; }
        default: break;   /* above 10: nothing */
        }
    }
    ctx->host_depth--;
}
