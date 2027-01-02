/* local (2027-01-01): the third draw writer of w6's command writer (jobmod_e8de8458194f, image 220), by hand.
 *
 * 0xC2F8 draws one light: a box of scenery around it is drawn with the light's pixel program, added to the picture.
 *   G globals (Q = G + 1152: the registers and places to fill in, < 0 = not used), M box -> view matrix, D draw, F flags,
 *   T the light's record (32 bytes: [0] off, [1] a rare sort, +2 colour as three halves, +8 size as a half, +12 and +16 where
 *   it starts to fade and ends, +20 four words passed on), B buffer, S state cache, C counters.
 * A value goes either into a constant register (a block in the buffer) or into the pixel program itself: the program lies at
 * G + 10896, the places of each of its constants in a table at G + 10640 (e8_patch). A changed program is copied to main
 * memory, to the next free place of a ring, and the commands name that copy (e8_program).
 *
 *   1. the colour times how near the light is (G + 652 .. 656); black: nothing to draw
 *   2. matrix, colour, fade range, place; the depths the light reaches, so that the GPU leaves out everything else
 *   3. the eye inside the box: the far sides are drawn where something is in front of them; outside: the near ones
 *
 * All numbers are worked out before anything is written. Returns 0 with nothing written when the call is one of the rare
 * sorts (spot lights at Q + 0xA0, Q + 0x98, T[1]) or a matrix cannot be inverted: then the lifted code does it. The version
 * before is off=prev4_e8de. */
#pragma once

static int s_e8_prev4 = -1;
static __attribute__((noinline, cold)) void e8_prev4_init(void) { s_e8_prev4 = spu_native_offmask("prev4_e8de"); }
#define E8_PREV4() __builtin_expect((s_e8_prev4 < 0 ? e8_prev4_init() : (void)0, SPU_NATIVE_OFF_NOW(s_e8_prev4)), 0)
void jobmod_e8de8458194f_eDF40_rc_spu_func_00011340(spu_context* ctx);
void jobmod_e8de8458194f_eDF40_rc_spu_func_00012088(spu_context* ctx);

/* row `row` of constant `reg` at all its places in the pixel program; v: the words with their halves swapped, as the GPU has them */
D4_INL void e8_patch(uint8_t* ls, uint32_t G, uint32_t reg, const int row, __m128i v)
{
    const uint32_t tab = G + 10640, at = (tab + d4_r32(ls + ((tab + 4 * reg + 24 + 4 * (uint32_t)row) & SPU_LS_MASK & ~3u))) & SPU_LS_MASK & ~1u;
    const uint8_t* const e = ls + at; uint32_t n = d4_r16(e); uint8_t* const prog = ls + G + 10896;
    if (__builtin_expect(at + 2 + 2 * n > SPU_LS_SIZE, 0)) n = (SPU_LS_SIZE - at) / 2 - 1;
    for (uint32_t i = 0; i < n; i++) _mm_storeu_si128((__m128i*)(prog + 16u * e[3 + 2 * i]), v);
}
D4_INL __m128i e8_swap_f(__m128 v) { return _mm_shuffle_epi8(_mm_castps_si128(v), _mm_setr_epi8(1,0,3,2, 5,4,7,6, 9,8,11,10, 13,12,15,14)); }
D4_INL __m128i e8_swap_m(const uint8_t* p) { return _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)p), _mm_setr_epi8(2,3,0,1, 6,7,4,5, 10,11,8,9, 14,15,12,13)); }
D4_INL void e8_put_f(e8_out* o, uint32_t reg, __m128 v) { uint8_t* p = e8_open(o, 24, 0x5ABC); if (p) { e8_head(p, reg, 1); e8_row(p + 8, v); } }
D4_INL void e8_put_m(e8_out* o, uint32_t reg, const uint8_t* src) { uint8_t* p = e8_open(o, 24, 0x5ABC); if (p) { e8_head(p, reg, 1); memcpy(p + 8, src, 16); } }
D4_INL void e8_put_3(e8_out* o, uint32_t reg, const __m128* r) { uint8_t* p = e8_open(o, 56, 0x5CC0); if (p) { e8_head(p, reg, 3); for (int i = 0; i < 3; i++) e8_row(p + 8 + 16 * i, r[i]); } }
D4_INL void e8_put_w(e8_out* o, uint32_t what, uint32_t v, uint32_t ret) { uint8_t* p = e8_open(o, 8, ret); if (p) e8_w64(p, what, v); }

/* the changed pixel program to main memory: G + 28 where the ring's position is kept, G + 36 its end, G + 32 the GPU's offset */
static __attribute__((noinline)) void e8_program(e8_out* o, uint32_t G, uint32_t C, uint32_t tag)
{
    spu_context* ctx = o->ctx; uint8_t* ls = ctx->ls;
    const uint32_t size = d4_r32(ls + G + 10640), room = (size + 127) & ~127u, limit = d4_r32(ls + G + 36);
    ctx->gpr[3] = e8_v(d4_r32(ls + G + 28)); ctx->gpr[4] = e8_v(room);
    e8_call(ctx, jobmod_e8de8458194f_eDF40_rc_spu_func_00012088, 0x12088, 0xE3B0, o->vsp, 2);
    ls = ctx->ls; const uint32_t old = ctx->gpr[3]._u32[0];
    const uint32_t ea = size && old + room <= limit ? old : 0;
    ctx->int_enable = 0;
    spu_wrch(ctx, MFC_LSA, spu_make_preferred_u32(G + 10896)); spu_wrch(ctx, MFC_EAL, spu_make_preferred_u32(ea));
    spu_wrch(ctx, MFC_Size, spu_make_preferred_u32(size)); spu_wrch(ctx, MFC_TagID, spu_make_preferred_u32(tag));
    spu_wrch(ctx, MFC_Cmd, spu_make_preferred_u32(0x20));
    ctx->int_enable = 1;
    e8_w32(ls + C + 12, d4_r32(ls + C + 12) + 1);
    e8_w32(ls + C + 16, d4_r32(ls + C + 16) + room);
    e8_put_w(o, 0x000408E4u, (d4_r32(ls + G + 32) + ea) | 2u, 0xEB28);
    e8_wait(ctx, tag);
}

/* clip space back to the view for this job's projection: G + 48 .. 111 turned round (0x11340) times G + 112 .. 175. Only
 * the z of its four rows is used. The same for all lights of a picture, so the last one is kept. */
typedef struct { uint8_t in[128], row0[16]; float z[4]; int ok; } e8_back;
static __declspec(thread) e8_back s_e8_back;
static __attribute__((noinline, cold)) void e8_back_new(spu_context* ctx, u128 vsp, uint32_t G, e8_back* k)
{
    uint8_t* const ls = ctx->ls; const uint32_t sp = vsp._u32[0];
    memcpy(ls + sp + 0x300, ls + G + 48, 64);
    ctx->gpr[3] = spu_ai(spu_ai(vsp, 400), 432); ctx->gpr[4] = spu_ai(spu_ai(vsp, 400), 368);
    e8_call(ctx, jobmod_e8de8458194f_eDF40_rc_spu_func_00011340, 0x11340, 0xCBE0, vsp, 2);
    __m128 b[4], o;
    for (int i = 0; i < 4; i++) b[i] = e8_fq(ls + sp + 0x340 + 16 * i);
    for (int i = 0; i < 4; i++) { o = e8_mix4(b, e8_fq(ls + G + 112 + 16 * i)); k->z[i] = d4_lane(o, 2); }
    memcpy(k->in, ls + G + 48, 128); memcpy(k->row0, ls + sp + 0x340, 16); k->ok = 1;
}
/* the depth (0 .. 1) of a point `t` in front of the eye; *bad: nothing to divide by */
D4_INL float e8_depth(const uint8_t* ls, uint32_t G, float t, int* bad)
{
    __m128 p[4]; for (int i = 0; i < 4; i++) p[i] = e8_fq(ls + G + 48 + 16 * i);
    const __m128 c = e8_mix4(p, _mm_blend_ps(e8_fq(ls + 0x121A0), d4_sp(t), 4));
    const float w = _mm_cvtss_f32(e8_sp(c, 3));
    *bad |= (d4_u(w) >> 23 & 0xFF) - 1u > 238u;
    return d4_fma(e8_rcp(w), d4_mul(d4_lane(c, 2), 0.5f), 0.5f);
}
/* one over the length of v; *bad: no length */
D4_INL float e8_unit(__m128 v, int* bad)
{
    const float q = d4_dot3(_mm_mul_ps(v, v));
    *bad |= (d4_u(q) >> 23 & 0xFF) - 1u > 200u;
    return d4_rsqrt(q);
}

static __attribute__((noinline)) int e8_light(spu_context* ctx, u128 vsp0, u128 vG, u128 vB, uint32_t M, uint32_t D, uint32_t F, uint32_t T, uint32_t S, uint32_t fresh, uint32_t tag, uint32_t C)
{
    uint8_t* ls = ctx->ls; uint8_t* const spu_rc_ls = ls;
    const uint32_t sp0 = vsp0._u32[0], G = vG._u32[0], B = vB._u32[0], Q = G + 1152, sp = sp0 - 1536;
#define QR(at) d4_r32(ls + Q + (at))
#define USED(r) ((int32_t)(r) > -1)
    if (__builtin_expect(((B | C | T) & 15) != 0 || (B | C | T) > 0x3FFFF || G > 0x3C000 || sp0 < 0x3000 || USED(QR(0xA0)) || USED(QR(0x98) & QR(0x9C)) || ls[T + 1], 0)) return 0;
    if ((ls[F] & 64) || ls[T]) { spu_ls_write128(ctx, sp0 + 0x10, spu_link(0x101B4)); return 1; }

    /* ---- 1. ---- */
    const __m128 m3 = e8_fq(ls + M + 48);
    const float nearer = d4_rf(ls + G + 652), farther = d4_rf(ls + G + 656);
    const float f = d4_clamp01(d4_mul(e8_rcp(d4_sub(farther, nearer)), d4_sub(farther, d4_length(m3))));
    const __m128 colour = _mm_mul_ps(d4_h2f3(ls + T + 2), d4_sp(f));
    if ((_mm_movemask_ps(_mm_cmpeq_ps(colour, _mm_setzero_ps())) & 7) == 7) { spu_ls_write128(ctx, sp0 + 0x10, spu_link(0x101B4)); return 1; }

    /* ---- the numbers ---- */
    const u128 vsp = spu_ai(spu_ai(vsp0, -512), -1024);
    const __m128 m[4] = { e8_fq(ls + M), e8_fq(ls + M + 16), e8_fq(ls + M + 32), m3 }, flip = _mm_castsi128_ps(_mm_set1_epi32((int)0x80000000u));
    const int whole = ls[G + 774] != 0; int bad = 0;
    const uint32_t r50 = QR(0x50), r54 = QR(0x54), r68 = QR(0x68), r6c = QR(0x6C), r70 = QR(0x70), r74 = QR(0x74);
    const int ranged = USED(r50 & r54), turned = USED(r68 & r6c), faced = USED(r70 & r74);
    __m128 range = m3, side2 = m3, side1 = m3, to[3], back[3]; float zmin = 0, zmax = 0, end;
    if (ranged) {
        float start = d4_rf(ls + T + 12); end = d4_rf(ls + T + 16);
        if (!whole) { const float s = d4_h2f(d4_r16(ls + T + 8)); start = d4_mul(start, s); end = d4_mul(end, s); }
        const float w = d4_sub(end, start);
        range = _mm_blend_ps(d4_sp(end), _mm_set_ss(e8_rcp(1.0f > w ? 1.0f : w)), 1);
        if (!whole) {   /* the nearest and the farthest depth it reaches */
            e8_back* const k = &s_e8_back;
            if (__builtin_expect(!k->ok || memcmp(k->in, ls + G + 48, 128), 0)) { e8_back_new(ctx, vsp, G, k); ls = ctx->ls; }
            else memcpy(ls + sp + 0x340, k->row0, 16);     /* 0x9838 passes on what the stack holds there */
            const float z = d4_add(d4_fma(k->z[2], d4_lane(m3, 2), d4_fma(k->z[1], d4_lane(m3, 1), d4_mul(k->z[0], d4_lane(m3, 0)))), k->z[3]);
            const float lo = d4_rf(ls + G + 272), hi = d4_rf(ls + G + 276);
            float a = d4_sub(z, end), b = d4_add(z, end);
            a = lo > a ? lo : a > hi ? hi : a; b = lo > b ? lo : b > hi ? hi : b;
            a = e8_depth(ls, G, a, &bad); b = e8_depth(ls, G, b, &bad);
            zmin = 0.0f > a ? 0.0f : a; zmax = 1.0f > b ? b : 1.0f;
        }
    }
    if (faced) {   /* two sides of the box, unit length */
        const __m128 v = _mm_xor_ps(m[2], flip);
        side2 = _mm_mul_ps(v, d4_sp(e8_unit(v, &bad)));
        if (USED(USED(r70) ? QR(0x80) : QR(0x84))) side1 = _mm_mul_ps(m[1], d4_sp(e8_unit(m[1], &bad)));
    }
    if (turned) {   /* from the view into the light, in units of its size, and back */
        __m128 raw[3], inv[3], k, r[4];
        e8_inverse(m, raw, inv, &k);
        bad |= (d4_u(_mm_cvtss_f32(k)) >> 23 & 0xFF) - 1u > 238u;
        const __m128 zero = _mm_setzero_ps(), one = e8_fq(ls + 0x12200);
        const __m128 t = _mm_fmadd_ps(e8_mix3(raw, _mm_xor_ps(m3, flip)), k, one);
        const __m128 size = _mm_max_ps(d4_h2f3(ls + T + 12), e8_fq(ls + 0x121B0));
        const __m128 s = _mm_mul_ps(_mm_setr_ps(e8_rcp(d4_lane(size, 0)), e8_rcp(d4_lane(size, 1)), e8_rcp(d4_lane(size, 2)), 0.0f), d4_sp(0.5f));
        const __m128 by[3] = { _mm_blend_ps(zero, s, 1), _mm_blend_ps(zero, s, 2), _mm_blend_ps(zero, s, 4) };
        const __m128 u[3] = { e8_fq(ls + 0x121D0), e8_fq(ls + 0x121E0), e8_fq(ls + 0x121F0) };
        for (int i = 0; i < 3; i++) r[i] = e8_mix3(u, e8_mix3(by, inv[i]));
        r[3] = _mm_add_ps(e8_mix3(u, _mm_add_ps(e8_mix3(by, t), zero)), e8_fq(ls + 0x121C0));
        __m128 lo = _mm_unpacklo_ps(r[0], r[2]), hi = _mm_unpackhi_ps(r[0], r[2]), l1 = _mm_unpacklo_ps(r[1], r[3]), h1 = _mm_unpackhi_ps(r[1], r[3]);
        to[0] = _mm_unpacklo_ps(lo, l1); to[1] = _mm_unpackhi_ps(lo, l1); to[2] = _mm_unpacklo_ps(hi, h1);
        e8_inverse(r, raw, inv, &k);
        bad |= (d4_u(_mm_cvtss_f32(k)) >> 23 & 0xFF) - 1u > 238u;
        const __m128 t2 = _mm_fmadd_ps(e8_mix3(raw, _mm_xor_ps(r[3], flip)), k, one);
        lo = _mm_unpacklo_ps(inv[0], inv[2]); hi = _mm_unpackhi_ps(inv[0], inv[2]); l1 = _mm_unpacklo_ps(inv[1], t2); h1 = _mm_unpackhi_ps(inv[1], t2);
        back[0] = _mm_unpacklo_ps(lo, l1); back[1] = _mm_unpackhi_ps(lo, l1); back[2] = _mm_unpacklo_ps(hi, h1);
    }
    if (__builtin_expect(bad, 0)) return 0;
    int inside = 0;
    if (!whole) {   /* the draw's box in the view against the eye's (G + 256, G + 280 the half of its side) */
        const __m128i w = _mm_loadu_si128((const __m128i*)(ls + D + 16)), w2 = _mm_loadu_si128((const __m128i*)(ls + D + 28));
        const __m128 a = d4_finq(_mm_shuffle_epi8(w, D4_BSWAP)), b = d4_finq(_mm_shuffle_epi8(w2, D4_BSWAP)), half = d4_sp(0.5f), noneg = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
        const __m128 c = _mm_mul_ps(_mm_add_ps(a, b), half), e = _mm_sub_ps(b, c);
        const __m128 at = _mm_add_ps(e8_mix3(m, c), m3);
        const __m128 o = _mm_fmadd_ps(e8_sp(e, 2), _mm_and_ps(m[2], noneg), _mm_fmadd_ps(e8_sp(e, 0), _mm_and_ps(m[0], noneg), _mm_mul_ps(e8_sp(e, 1), _mm_and_ps(m[1], noneg))));
        const __m128 eye = e8_fq(ls + G + 256), r = d4_sp(d4_rf(ls + G + 280));
        const __m128 in = _mm_and_ps(_mm_cmpgt_ps(_mm_add_ps(eye, r), _mm_sub_ps(at, o)), _mm_cmpgt_ps(_mm_add_ps(at, o), _mm_sub_ps(eye, r)));
        inside = (_mm_movemask_ps(in) & 7) == 7;
    }

    /* ---- the commands ---- */
    spu_ls_write128(ctx, sp0 + 0x10, spu_link(0x101B4));
    e8_out out = { ctx, vB, vsp, 1536, { 0, 0, B } };
    e8_load(&out);
    int dirty = (fresh & 0xFF) != 0; uint32_t reg;
    uint8_t* const cache = ls + S + 21616; uint8_t* p;
    if (!e8_same_matrix(ls + M, cache)) {
        memcpy(cache, ls + M, 64);
        if (USED(reg = QR(0x18)) && (p = e8_open(&out, 72, 0xF260)) != 0) { e8_head(p, reg, 4); memcpy(p + 8, ls + M, 64); }
        if (USED(reg = QR(0x1C))) {
            __m128 o[4]; e8_project(ls, G, m, o);
            if ((p = e8_open(&out, 72, 0xEB00)) != 0) { e8_head(p, reg, 4); for (int i = 0; i < 4; i++) e8_row(p + 8 + 16 * i, o[i]); }
        }
    }
    if (USED(reg = QR(0x44))) e8_put_f(&out, reg, colour);
    if (USED(reg = QR(0x48))) { e8_patch(ls, G, reg, 0, e8_swap_f(colour)); dirty = 1; }
    if (USED(reg = QR(0x4C))) e8_put_f(&out, reg, d4_sp(d4_mul(d4_flt(ls[F + 1]), d4_opaque(1.0f / 256.0f))));
    if (ranged) {
        if (USED(r50)) {
            e8_put_m(&out, r50, ls + M + 48); e8_put_f(&out, QR(0x58), range);
            if (USED(reg = QR(0x60))) e8_put_m(&out, reg, ls + T + 28);
        } else {
            e8_patch(ls, G, r54, 0, e8_swap_m(ls + M + 48)); e8_patch(ls, G, QR(0x5C), 0, e8_swap_f(range));
            if (USED(reg = QR(0x64))) e8_patch(ls, G, reg, 0, e8_swap_m(ls + T + 28));
            dirty = 1;
        }
        if (!whole) {
            e8_put_w(&out, 0x00040380u, 1, 0xEB50);
            if ((p = e8_open(&out, 12, 0xF2A8)) != 0) { e8_w32(p, 0x00080384u); e8_w64(p + 4, d4_u(zmin), d4_u(zmax)); }
        }
    }
    if (faced) {
        if (USED(r70)) {
            e8_put_m(&out, r70, ls + T + 20); e8_put_f(&out, QR(0x78), side2);
            if (USED(reg = QR(0x80))) e8_put_f(&out, reg, side1);
        } else {
            e8_patch(ls, G, r74, 0, e8_swap_m(ls + T + 20)); e8_patch(ls, G, QR(0x7C), 0, e8_swap_f(side2));
            if (USED(reg = QR(0x84))) e8_patch(ls, G, reg, 0, e8_swap_f(side1));
            dirty = 1;
        }
    }
    if (turned) {
        if (USED(r68)) { e8_put_m(&out, r68, ls + T + 20); e8_put_3(&out, QR(0x88), to); e8_put_3(&out, QR(0x90), back); }
        else {
            e8_patch(ls, G, r6c, 0, e8_swap_m(ls + T + 20));
            for (int i = 0; i < 3; i++) e8_patch(ls, G, QR(0x8C), i, e8_swap_f(to[i]));
            for (int i = 0; i < 3; i++) e8_patch(ls, G, QR(0x94), i, e8_swap_f(back[i]));
            dirty = 1;
        }
    }
    if (inside) e8_put_w(&out, 0x00040A6Cu, 516, 0xF308); else e8_put_w(&out, 0x00041830u, 1028, 0xE4F0);
    if (dirty) { e8_program(&out, G, C, tag); ls = ctx->ls; }
    if (__builtin_expect(!e8_state(ls, S, Q, D, &out.b), 0)) {
        e8_sync(&out);
        ctx->gpr[0] = spu_link(0xDB80); ctx->gpr[1] = vsp;
        ctx->gpr[3] = e8_v(S); ctx->gpr[4] = spu_ai(vG, 1152); ctx->gpr[5] = e8_v(D); ctx->gpr[6] = vB; ctx->gpr[7] = spu_ai(vsp, 32);
        s_spu_ext_frame = 1536; ctx->host_depth++; natp_e8de_5DE8(ctx); ctx->host_depth--; s_spu_ext_frame = 0;
        ls = ctx->ls; e8_load(&out);
    }
    e8_w32(ls + C + 8, d4_r32(ls + C + 8) + 1);
    e8_w32(ls + C + 20, d4_r32(ls + C + 20) + d4_r16(ls + D + 4));
    if (inside) e8_put_w(&out, 0x00040A6Cu, 515, 0xF0E8); else e8_put_w(&out, 0x00041830u, 1029, 0xF168);
    if (ranged) e8_put_w(&out, 0x00040380u, 0, 0xEBB0);
    e8_sync(&out);
    ctx->gpr[0] = spu_link(0x101B4); ctx->gpr[1] = vsp0;
    return 1;
#undef QR
#undef USED
}
