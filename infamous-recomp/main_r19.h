/* Included by main_native.cpp only, after main_r17b.h: the 25 hottest functions that were still translated on 2026-12-30, written by hand, same results bit for bit.
 * Here: objects that hang together, the memory scopes, walks through the scenery tree, one car's and one person's steps, the particles' starters. */
void func_00449FC0(ppu_context*); void func_0037A1B0(ppu_context*); void func_00321FA0(ppu_context*); void func_0055D80C(ppu_context*); void func_0055D82C(ppu_context*); void func_004D1B88(ppu_context*); void func_00361FD8(ppu_context*); void func_004B5BA8(ppu_context*); void func_004B5A08(ppu_context*); void func_004B5B30(ppu_context*); void func_0001B2A0(ppu_context*); void func_00023C18(ppu_context*); void func_00023BA8(ppu_context*); void func_001D7E50_nat(ppu_context*); void func_0037CA98(ppu_context*); void func_0037CC78(ppu_context*); void func_0037DEB8(ppu_context*); void func_003576C8(ppu_context*); void func_0041A520(ppu_context*); void func_002CFFE0(ppu_context*); void func_0022C0D8(ppu_context*); void func_003476F0(ppu_context*); void func_003465D0(ppu_context*); void func_00346830(ppu_context*); void func_0034CDD0(ppu_context*); void func_0034A358(ppu_context*); void func_004447C0(ppu_context*); void func_004D0D40(ppu_context*); void func_0046EFB8(ppu_context*); void func_004CF448(ppu_context*); void func_004D0238(ppu_context*);
void func_00045AC8(ppu_context*); void func_005006A8(ppu_context*); void func_004FFD58(ppu_context*); void func_003576C8(ppu_context*); void func_00289CD0(ppu_context*); void func_003621E0(ppu_context*); void func_0004E658(ppu_context*); void func_0028AD70(ppu_context*); void func_004FF150(ppu_context*); void func_00289FB8(ppu_context*);
void func_004B56E0(ppu_context*); void func_004B5E00(ppu_context*); void func_00354780(ppu_context*); void func_0009CCE8(ppu_context*); void func_000EF4A8(ppu_context*); void func_000F0990(ppu_context*); void func_00298A50(ppu_context*); void func_0025B7D8(ppu_context*); void func_0014BAF8(ppu_context*); void func_00280FB0(ppu_context*); void func_00243220(ppu_context*); void func_00388738(ppu_context*); void func_00444270(ppu_context*); void func_00448368(ppu_context*); void func_004B72B0(ppu_context*); void func_004B6068(ppu_context*); void func_0028B960(ppu_context*); void func_0034CE38(ppu_context*); void func_002B9E80(ppu_context*); void func_0032F708(ppu_context*); void func_00251490(ppu_context*); void func_00253B08(ppu_context*); void func_0022C1C8(ppu_context*); void func_0036C810(ppu_context*); void func_00362588(ppu_context*); void func_00362820(ppu_context*); void func_00019BB0(ppu_context*);
PORT_LOCAL_NS {
/* ---- 0009CCE8, 000EF4A8, 000F0990: what hangs together with an object ----
 * An object: +4 its class, +14 what it hangs on, +20 {its group, ..}, +24 (16 bits) the place in the group's table of what it hangs on. A class: +A8 state (13 hex = in the world), +AB kind. */
inline uint32_t rl_group(uint32_t o) { const uint32_t q = rd32(o + 0x20); return q ? rd32(q) : 0; }
inline uint32_t rl_up(uint32_t o)
{
    const uint32_t g = rl_group(o); if (!g) return 0;
    const int32_t i = (int16_t)rd16(o + 0x24); if (i < 0) return 0;
    const uint32_t e = rd32(rd32(g + 0x10) + 4 * (uint32_t)i); return e ? rd32(e) : 0;
}
/* the object with this number: the one of the wanted class, else one of kind 2, A, 8 in this order; the map at +274 {buckets, table}, a node {number, number, object, next}; seen = the class shown at the moment */
uint32_t rl_who(uint32_t map, uint32_t want, uint32_t id, uint32_t seen)
{
    const uint32_t n = rd32(map + 0x274); if (!n) return 0;
    uint32_t v[256], k = 0;
    for (uint32_t p = rd32(rd32(map + 0x278) + id % n * 4); p && k < 256; p = rd32(p + 0xC)) if (rd32(p) == id && rd32(p + 4) == id) v[k++] = rd32(p + 8);
    if (!k) return 0;
    for (uint32_t i = 0; i < k; i++) if (rd32(v[i] + 4) == want) return rd8(want + 0xA8) == 0x13 || rd32(seen + 0x6884) == want ? v[i] : 0;
    const int own = (int8_t)rd8(want + 0xAB);
    for (const int kind : { 2, 0xA, 8 }) {
        if (kind == own && own != 8) continue;
        for (uint32_t i = 0; i < k; i++) { const uint32_t w = rd32(v[i] + 4); if (rd8(w + 0xAB) == kind) return rd8(w + 0xA8) == 0x13 ? v[i] : 0; }
    }
    return 0;
}
/* a growing list with a quick "surely not in it" */
struct RlSet {
    uint32_t n = 0, cap; uint64_t bits[8] = {}; alignas(32) uint32_t v[1032];
    static uint32_t h(uint32_t x) { return x * 0x9E3779B1u >> 23; }
    inline void put(uint32_t x) { v[n++] = x; bits[h(x) >> 6] |= 1ull << (h(x) & 63); }
    inline bool has(uint32_t x) const
    {
        if (!(bits[h(x) >> 6] >> (h(x) & 63) & 1)) return false;
        const __m256i q = _mm256_set1_epi32((int)x);
        for (uint32_t i = 0; i < n; i += 8) { const uint32_t m = (uint32_t)_mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpeq_epi32(q, _mm256_load_si256((const __m256i*)(v + i))))); if (m) return i + (uint32_t)__builtin_ctz(m) < n; }
        return false;
    }
};
/* everything reached from what is in the list, one after the other; every object names the others by number (+20 {numbers, how many}). Numbers are known ahead, so their buckets and nodes are asked for early */
void rl_all(RlSet& L, uint32_t map, uint32_t seen)
{
    const uint32_t nb = rd32(map + 0x274), tab = rd32(map + 0x278);
    for (uint32_t i = 0; i < L.n; i++) {
        const uint32_t o = L.v[i], want = rd32(o + 4); if (i + 4 < L.n) { w_pre(L.v[i + 4]); w_pre(L.v[i + 4] + 0x20); }
        const int32_t m = (int32_t)rd32(o + 0x24); const uint32_t ids = rd32(o + 0x20);
        for (int32_t j = 0; j < m; j += 16) {
            const int32_t e = m - j < 16 ? m - j : 16; uint32_t b[16];
            if (nb) { for (int32_t k = 0; k < e; k++) { b[k] = tab + rd32(ids + 4 * (uint32_t)(j + k)) % nb * 4; w_pre(b[k]); } for (int32_t k = 0; k < e; k++) { b[k] = rd32(b[k]); w_pre(b[k]); } for (int32_t k = 0; k < e; k++) if (b[k]) w_pre(rd32(b[k] + 8) + 4); }
            for (int32_t k = 0; k < e; k++) {
                const uint32_t x = rl_who(map, want, rd32(ids + 4 * (uint32_t)(j + k)), seen); if (!x || L.has(x)) continue;
                if ((int32_t)L.cap <= (int32_t)L.n) return;
                L.put(x);
            }
        }
    }
}
inline uint32_t rl_seen(uint32_t toc) { return rd32(rd32(toc - 0x7EDC) - 0x8000); }
}
static void n_09CCE8(ppu_context* c) { const uint32_t t = wa(c, 2); c->gpr[3] = rl_who(wa(c, 3), wa(c, 4), wa(c, 5), rl_seen(t)); }
static void n_0EF4A8(ppu_context* c)
{
    const uint32_t o = wa(c, 3), l = wa(c, 4), t = wa(c, 2); if (!o) return;
    const uint32_t n = rd32(l + 4), p = rd32(l), cap = rd32(l + 0xC); if (n > 1000 || cap > 1024) { func_000EF4A8(c); drain(c); return; }
    RlSet L; L.cap = cap; for (uint32_t i = 0; i < n; i++) L.put(rd32(p + 4 * i));
    L.put(o); rl_all(L, rd32(rd32(t - 0x7E48) - 0x7FFC), rl_seen(t));
    for (uint32_t i = n; i < L.n; i++) wk_w32(p + 4 * i, L.v[i]);
    wk_w32(l + 4, L.n);
}
/* 000F0990: all objects of a class that stand in a relation to another one: r4 = relation (lowest byte) and flags, r5 class number, r6 the other object, r7 where to look (0 = with the other one's group), r8 room, r9 results */
static void n_0F0990(ppu_context* c)
{
    const uint32_t how = wa(c, 4), kind = wa(c, 5), from = wa(c, 6), mode = how & 255, out = wa(c, 9), T = rd32(wa(c, 2) - 0x7E48); const int32_t room = (int32_t)wa(c, 8); uint32_t in = wa(c, 7);
    if (kind == ~0u || (!from && mode != 5)) { c->gpr[3] = 0; return; }
    if (!in && from) { const uint32_t q = rd32(rd32(from + 0x14) + 0x20); in = q ? rd32(q) : 0; }
    uint32_t chain[256], nc = 0;   /* what the other one hangs on, upwards */
    if (mode <= 6 && (0x5A >> mode & 1)) for (uint32_t y = rd32(from + 0x14); y; y = rl_up(y)) { if (nc == 256) { func_000F0990(c); drain(c); return; } chain[nc++] = y; }
    const auto at = [&](uint32_t x) -> int32_t { for (uint32_t i = 0; i < nc; i++) if (chain[i] == x) return (int32_t)i; return -1; };
    const uint32_t map = rd32(T - 0x7FFC); alignas(32) RlSet L; if (in) { L.cap = 256; L.put(in); rl_all(L, map, rl_seen(wa(c, 2))); }
    const uint32_t k = kind * 0x95675u, row = k - (uint32_t)((uint64_t)k * 0x80C121B3u >> 40) * 0x1FD, near_ = 0x7FFFFFFF; const bool any = (how & 0x400) || !in;
    static uint32_t s_seq[64][64]; uint32_t* const seq = s_seq[kind * 0x9E3779B1u >> 26]; uint32_t step = 0;   /* the class's objects of the last time: hints only */
    int32_t n = 0; uint32_t best = near_;
    for (uint32_t x = rd32(map + 0x4238 + row * 8); x; x = rd32(x + 0x10)) {
        if (step < 60) { const uint32_t f = seq[step + 4]; w_pre(f); w_pre(f + 0x20); if (seq[step] != x) seq[step] = x; step++; }
        if (rd32(x + 0xC) != kind) continue;
        if (!any && !L.has(rl_group(x))) continue;
        bool add = false;
        switch (mode) {
        case 1: for (uint32_t y = x; y; y = rl_up(y)) { const int32_t i = at(y); if (i >= 0) { add = i == 0; break; } } break;
        case 2: add = rl_up(x) == rd32(from + 0x14); break;
        case 3: add = at(x) > 0; break;
        case 4: { int32_t i = -1; for (uint32_t y = x; y && i < 0; y = rl_up(y)) i = at(y); const uint32_t d = i < 0 ? near_ : (uint32_t)i; if (d > best) break; if (d < best) { best = d; n = 0; } add = true; break; }
        case 5: add = true; break;
        case 6: add = at(x) >= 0; break;
        default: break;
        }
        if (add) { if (n < room) wk_w32(out + 4 * (uint32_t)n, x); n++; }
    }
    if (!(how & 0x200) && n > room) n = room;
    c->gpr[3] = (uint32_t)n;
}
/* ---- small mathematics ---- */
PORT_LOCAL_NS {
constexpr float rl_f(uint32_t w) { return __builtin_bit_cast(float, w); }
inline float rl_atan1(float q, uint32_t k)   /* 00445400: of a share 0..1; k says which eighth of the circle */
{
    static const float add[8] = { 0.0f, rl_f(0x3F060A92), rl_f(0x3FC90FDB), rl_f(0x3F860A92), rl_f(0x3FC90FDB), rl_f(0x40060A92), rl_f(0x40490FDB), rl_f(0x40278D36) };
    constexpr float R3 = rl_f(0x3FDDB3D7), E = rl_f(0x39800000);
    if (q > rl_f(0x3E8930A3)) { k |= 1; const float u = (float)((double)q * R3 - 1.0); q = u / (q + R3); }
    if (-E > q || q > E) {
        const float x2 = q * q, x3 = q * x2, t = (float)((double)x2 * rl_f(0x3DA9942B) + rl_f(0x3F592AB8)), u = (float)((double)x3 * rl_f(0x3F03D56A) + q), d = (float)((double)x2 * t + 1.0);
        q = u / d;
    }
    if (k & 2) q = -q;
    q += add[k & 7]; return k & 8 ? -q : q;
}
inline float rl_atan2(float y, float x)
{
    const uint32_t iy = __builtin_bit_cast(uint32_t, y), ix = __builtin_bit_cast(uint32_t, x), E = 0x7F800000; uint32_t k = iy >> 31 << 3;
    if (__builtin_expect((iy & E) != E && (ix & E) != E, 1)) {
        y = fabsf(y); if (ix >> 31) { x = -x; k ^= 6; }
        if (x < y) return rl_atan1(x / y, k ^ 2);
        return rl_atan1(ix << 1 ? y / x : 0.0f, k);
    }
    const auto kind = [](uint32_t w) { return (w & 0x7F800000) != 0x7F800000 ? (w << 1 ? -1 : 0) : w & 0x7FFFFF ? 2 : 1; }; const int cy = kind(iy), cx = kind(ix);
    if (cy == 2) return y; if (cx == 2) return x;
    if (ix >> 31) k |= 6; if (cy == 1) k ^= 2; return rl_atan1(cy == cx ? 1.0f : 0.0f, k);
}
}
static void n_444270(ppu_context* c) { c->fpr[1] = rl_atan2((float)c->fpr[1], (float)c->fpr[2]); }
/* 00388738: one step of f3 seconds from f1 towards f2 with at most v2.x speed, v2.y left at the end and v2.z slowing down; r9 = where the speed goes */
static void n_388738(ppu_context* c)
{
    const V v = ldv(&c->vr[2]); const float x = j0(v), y = j1(v), z = j2(v), to = (float)c->fpr[2]; const uint32_t out = wa(c, 9); constexpr float S = rl_f(0x38D1B717);
    if (x < S) { if (out) wk_w32(out, 0); return; }
    float d = (float)c->fpr[1] - to, t = (float)c->fpr[3], r = 0, s = 0; const bool neg = d < 0; if (neg) d = -d;
    const float lim = (y + x) * (z * 0.5f); bool go = true;
    if (!(d < lim)) { const float a = (d - lim) / x; if (t > a) { t -= a; d = lim; } else { r = (float)-((double)t * x - d); s = -x; go = false; } }
    if (go && !(z < rl_f(0x322BCC77))) {
        const float a = (x - y) / (z + z), a2 = a + a, m = -d * (a * -4.0f), q = (float)((double)y * y + m); if (q < 0) { func_00388738(c); drain(c); return; }
        const float p = y / a2, w = sqrtf(q) / a2, r1 = w - p, r2 = -p - w, root = fabsf(w) < S ? -p : r2 < r1 ? r1 : r2, u = root - t;
        if (u > 0) { r = (float)((double)u * y + (u * (u * (x - y))) / (z + z)); s = (u * (y - x)) / z - y; } else s = -y;
    }
    if (neg) { r = to - r; s = -s; } else r = r + to;
    if (out) c_wf(out, s); c->fpr[1] = r;
}
/* 0025B7D8: the first entry with this name, capitals or not; the entries, their records and the names lie apart, so they are asked for some ahead */
static void n_25B7D8(ppu_context* c)
{
    const uint32_t l = wa(c, 3) + 0x88, s = wa(c, 4), tab = rd32(rd32(wa(c, 2) - 0x6930)), a = rd32(l); const int32_t n = (int32_t)rd32(l + 4);
    const auto low = [&](uint8_t x) -> uint8_t { return rd16(tab + 2 * x) & 2 ? (uint8_t)(x + 0x20) : x; };
    uint8_t want[128]; uint32_t len = 0; if (n > 0) for (;;) { if (len == 128) { func_0025B7D8(c); drain(c); return; } const uint8_t b = rd8(s + len); want[len++] = low(b); if (!b) break; }
    for (int32_t i = 0; i < n; i += 16) {
        const int32_t m = n - i < 16 ? n - i : 16; uint32_t e[16], t[16];
        for (int32_t k = 0; k < m; k++) { e[k] = rd32(a + 4 * (uint32_t)(i + k)); w_pre(e[k] + 0x10); }
        for (int32_t k = 0; k < m; k++) { t[k] = rd32(e[k] + 0x10); w_pre(t[k] + 4); }
        for (int32_t k = 0; k < m; k++) { const uint32_t o = rd32(t[k] + 4); if (!o) { func_0025B7D8(c); drain(c); return; } t[k] += o; w_pre(t[k]); }
        for (int32_t k = 0; k < m; k++) { uint32_t j = 0; for (;; j++) { const uint8_t b = rd8(t[k] + j); if (low(b) != want[j]) break; if (!b) { c->gpr[3] = e[k]; return; } } }
    }
    c->gpr[3] = 0;
}
/* 0014BAF8: a material's up to 20 values, each put in place by its own object */
static void n_14BAF8(ppu_context* c)
{
    const uint32_t o = wa(c, 3), a = rd32(o + 0x10), m = rd32(a + 0x14), row = rd32(m + 0x78) + 20 * rd32(a + 0x18), objs = rd32(m + 0x88); JFrame f(c, 0xA0);
    for (uint32_t i = 0; i < 20; i++) { const uint32_t b = rd8(row + i); if (b != 0xFF) w_pre(rd32(objs + 4 * b)); }
    for (uint32_t i = 0; i < 20; i++) { const uint32_t b = rd8(row + i); if (b == 0xFF) continue; c->gpr[3] = rd32(rd32(m + 0x88) + 4 * b); c->gpr[4] = o; c->gpr[5] = rd32(o + 0x14); jvcall(c, (uint32_t)c->gpr[3], 8); }
}
/* 00280FB0: an object after its movement: its bones, its cloth, and what hangs on it */
static void n_280FB0(ppu_context* c)
{
    const uint32_t o = wa(c, 3); JFrame f(c, 0x90); { JFrame g(c, 0x80); c_vcall(c, o, 0x90); } c_follow(c, o);
    const uint32_t x = rd32(o + 0x160); if (x && rd32(x + 0x62C)) { c->gpr[4] = 0; c_vcall(c, o, 0x84); }
    if (r_free(o)) { c->gpr[3] = rd32(o + 0x11C); n_114250(c); c_after(o + 0x120 + 0x18); }
    for (uint32_t n = rd32(o + 0x110); n != rd32(o + 0x118); n = rd32(n + 0x20)) {
        if (!n) continue; w_pre(rd32(n + 0x20)); const int32_t k = sc_kind(c, n); if (k > 3 && k <= 0x68) c_vcall(c, n, 0x88);
    }
}
/* 00448368: memmove */
static void n_448368(ppu_context* c)
{
    const uint32_t d = wa(c, 3), s = wa(c, 4); const uint64_t n = c->gpr[5]; if (d == s || !n) { c->gpr[3] = d; return; } if (n > 0x4000) { func_00448368(c); drain(c); return; }
    bool seen = false; for (uint32_t l = d >> 7; l <= (d + (uint32_t)n - 1) >> 7; l++) seen |= g_v243a_stflag[l] != 0;
    if (!seen) { memmove(vm_base + d, vm_base + s, n); c->gpr[3] = d; return; }
    if ((d | (uint32_t)n) & 3) { func_00448368(c); drain(c); return; }
    alignas(16) uint8_t t[0x4000]; memcpy(t, vm_base + s, n); fx_put(d, t, (uint32_t)n); c->gpr[3] = d;
}
/* ---- 0032F708: eight parts that turn by themselves: +8 the object, +C seconds for a turn, +50 their fixed angle, +54 the running one ---- */
static void n_32F708(ppu_context* c)
{
    const uint32_t o = wa(c, 3), G = rd32(rd32(wa(c, 2) - 0x7B2C) - 0x7FF4); const float dt = (float)c->fpr[1]; JFrame f(c, 0x1D0);
    { const uint32_t b = rd32(o + 0x2E0); for (uint32_t i = 0; i < 8; i++) { const uint32_t e = b + i * 0x280; w_pre(e + 8); w_pre(e + 0x50); } for (uint32_t i = 0; i < 8; i++) { const uint32_t p = rd32(b + i * 0x280 + 8); if (p) { w_pre(p); w_pre(p + 0x80); } } }
    const V Z = _mm_setzero_ps(), H = _mm_set1_ps(0.5f), one = _mm_set1_ps(1.0f), sg = _mm_castsi128_ps(_mm_set1_epi32(INT32_MIN)); const __m128i i1 = _mm_set1_epi32(1);
    for (uint32_t i = 0; i < 8; i++) {
        const uint32_t e = rd32(o + 0x2E0) + i * 0x280; if (!rd32(e + 8)) continue;
        const float w = dt / rdf(e + 0xC), a0 = rdf(e + 0x54); c_wf(e + 0x58, w); const float a = jwrap(c, (float)((double)w * rdf(G + 8) + a0)); const float fix = rdf(e + 0x50) * 0.5f; c_wf(e + 0x54, a); const uint32_t p = rd32(e + 8);
        const V h = _mm_setr_ps(fix, a * 0.5f, 0, 0), q = jmad(h, _mm_set1_ps(rl_f(0x3F22F983)), Z); const __m128i n = _mm_cvttps_epi32(_mm_add_ps(q, _mm_or_ps(_mm_and_ps(q, sg), H))), n1 = _mm_add_epi32(n, i1); const V fn = _mm_cvtepi32_ps(n);
        const V x = _mm_sub_ps(_mm_sub_ps(h, _mm_mul_ps(fn, _mm_set1_ps(rl_f(0x3FC90FDA)))), _mm_mul_ps(fn, _mm_set1_ps(rl_f(0x33A22169)))), xx = jmad(x, x, Z);
        const V co = jmad(jmad(jmad(xx, _mm_set1_ps(rl_f(0xBAB24993)), _mm_set1_ps(rl_f(0x3D2AA036))), xx, _mm_set1_ps(rl_f(0xBEFFFFDF))), xx, one);
        const V si = jmad(jmad(jmad(xx, _mm_set1_ps(rl_f(0xB94C8C6E)), _mm_set1_ps(rl_f(0x3C088342))), xx, _mm_set1_ps(rl_f(0xBE2AAAA1))), jmad(xx, x, Z), x);
        const auto pick = [&](__m128i m) { return _mm_xor_ps(_mm_blendv_ps(si, co, _mm_castsi128_ps(_mm_slli_epi32(m, 31))), _mm_castsi128_ps(_mm_slli_epi32(_mm_srli_epi32(m, 1), 31))); }; const V S = pick(n), C = pick(n1);
        const auto unit = [&](V v) { const V s2 = jmad(v, v, Z); return jmad(v, _mm_set1_ps(jrsq(((j0(s2) + j1(s2)) + j2(s2)) + w_lane(s2, 3))), Z); };
        const V u = unit(_mm_setr_ps(0, 0, j0(S) + 0.0f, j0(C))), t = unit(_mm_setr_ps(0, j1(S) + 0.0f, 0, j1(C))), m = _mm_sub_ps(Z, u);
        const V A = _mm_shuffle_ps(u, m, _MM_SHUFFLE(0, 1, 2, 3)), t1 = _mm_shuffle_ps(m, u, _MM_SHUFFLE(3, 3, 2, 2)), t2 = _mm_shuffle_ps(u, m, _MM_SHUFFLE(1, 1, 0, 0)), t3 = _mm_shuffle_ps(u, m, _MM_SHUFFLE(0, 0, 1, 1)), t4 = _mm_shuffle_ps(u, m, _MM_SHUFFLE(2, 2, 3, 3));
        const V B = _mm_shuffle_ps(t1, t2, _MM_SHUFFLE(2, 0, 2, 0)), D = _mm_shuffle_ps(t3, t4, _MM_SHUFFLE(2, 0, 2, 0));
        const V r = jmad(D, jspl(t, 2), jmad(B, jspl(t, 1), jmad(A, jspl(t, 0), jmad(u, jspl(t, 3), Z)))); c_stv(p + 0x80, r); c_vcall(c, p, 0x48);
    }
}
/* ---- 00243220: what a car's speed (+2E4) switches and sets: lights and parts from 100 and from 250 on, the strength of its effects, its sounds ---- */
void func_0021E558(ppu_context*); void func_0021AFC8(ppu_context*); void func_00242EA0(ppu_context*); void func_00242DC0(ppu_context*); void func_001E25A8(ppu_context*); void func_001C0270(ppu_context*); void func_001BFD50(ppu_context*);
void func_0001B2A0(ppu_context*); void func_00126C30(ppu_context*); void func_00240138(ppu_context*); void func_002406E0(ppu_context*);
static void n_243220(ppu_context* c)
{
    const uint32_t o = wa(c, 3), T = rd32(wa(c, 2) - 0x7C60); int late = 0;
    {
        JFrame f(c, 0x130); const float v = fabsf(rdf(o + 0x2E4)); const auto each = [&](uint32_t l, void (*fn)(ppu_context*)) { for (int32_t i = 0; i < (int32_t)rd32(l + 4); i++) { const uint32_t p = rd32(rd32(l) + 4 * (uint32_t)i); if (p) ls_call(c, fn, p); } };
        w_pre(o + 0x330); w_pre(o + 0x350);
        if (!(v < rdf(T - 0x7F2C))) {
            if (!rd8(o + 0x350)) { const uint32_t p = rd32(o + 0x2A4); wk_w8(o + 0x350, 1); if (p) ls_call(c, func_001E25A8, p, 1); each(o + 0x2A8, func_0021E558); ls_call(c, func_00242EA0, o); }
        } else if (rd8(o + 0x350)) { const uint32_t p = rd32(o + 0x2A4); wk_w8(o + 0x350, 0); if (p) ls_call(c, func_001E25A8, p, 0); each(o + 0x2A8, func_0021AFC8); ls_call(c, func_00242DC0, o); }
        const uint8_t fast = !(v < rdf(T - 0x7F24));
        if (rd8(o + 0x351) != fast) { wk_w8(o + 0x351, fast); const int32_t n = (int32_t)rd32(o + 0x358); for (int32_t i = 0; i < n; i++) ls_call(c, fast ? func_001C0270 : func_001BFD50, o, rd32(rd32(o + 0x354) + 4 * (uint32_t)i)); }
        const float one = rdf(T - 0x7FEC), zero = rdf(T - 0x8000), top = rdf(o + 0x320), full = top - one >= 0 ? top : one, x = fabsf(rdf(o + 0x2E4)) / full, x1 = x - one >= 0 ? one : x, x01 = x1 >= 0 ? x1 : zero;
        const uint32_t K = rd32(T - 0x7F34), B = rd32(T - 0x7FCC);
        {   /* a curve over the share of the top speed, held within two limits */
            const float a = one * rdf(K) + 0.0f, b = x * rdf(K + 4) + 0.0f, d = x * x * rdf(K + 8) + 0.0f; const V r = w_max(w_min(_mm_set1_ps((a + b) + d), _mm_set1_ps(rdf(B + 0x80))), _mm_set1_ps(rdf(B + 0x7C))); const float s = j0(r), low = rdf(rd32(wa(c, 2) - 0x7C90) - 0x7FC8), t = s >= 0 ? s : low;
            const int32_t n = (int32_t)rd32(o + 0x2BC); const uint32_t a0 = rd32(o + 0x2B8); for (int32_t i = 0; i < n; i++) w_pre(rd32(a0 + 4 * (uint32_t)i) + 0x1A0);
            for (int32_t i = 0; i < n; i++) { const uint32_t p = rd32(a0 + 4 * (uint32_t)i); if (p) c_wf(p + 0x1A0, t); }
        }
        if (rd32(o + 0x2C8)) { const V e = ldg(o + 0x330); const float a = j0(e); c_wf(rd32(o + 0x2C8) + 0x1AC, (j1(e) - a) * x01 + a); }
        if (const uint32_t p = rd32(o + 0x2E8), q = rd32(o + 0x2EC); p | q) {   /* 00241A88 */
            const float h = rdf(rd32(T - 0x7F44)), g = 126.0f - one; int32_t k = jtrunc(floorf((g * (one - x01) + one) + h)); k = k <= 0 ? 1 : k > 0x7E ? 0x7E : k;
            if (p) { wk_w32(p + 0xC8, rd32(p + 0xC8) | 8); wk_w8(p + 0xCF, (uint8_t)k); } if (const uint32_t q2 = rd32(o + 0x2EC)) { wk_w32(q2 + 0xC8, rd32(q2 + 0xC8) | 8); wk_w8(q2 + 0xCF, (uint8_t)k); }
        }
        if (const uint32_t p = rd32(o + 0x348)) { const float a = fabsf(rdf(o + 0x2E4)) / rdf(o + 0x34C); const uint32_t q = rd32(p + 0x8C); if (q && rdf(q + 0x30) != a) { c->gpr[3] = p; c->fpr[1] = a; func_0001B2A0(c); drain(c); } }
        if (rd32(o + 0x2CC) && fabsf(rdf(o + 0x2E4)) > rdf(B)) {
            const uint32_t w = ls_call(c, func_00126C30, o); if (ls_call(c, func_00240138, o, w) & 255) { if (fabsf(rdf(o + 0x2E4) - rdf(o + 0x2F4)) > rdf(T - 0x7F1C)) ls_call(c, func_002406E0, o, 0); late = 1; }
        }
    }
    if ((rd32(o + 0x2F0) != ~0u) == (late != 0)) { c->gpr[3] = o; c->gpr[4] = (uint64_t)late; return; } ls_call(c, func_002406E0, o, (uint32_t)late);
}
/* ---- 004B72B0, 004B6068: one block's scenery tree: a stream of small commands (jump over, box, how near, own matrix, thing); what a thing's size over its distance gives goes on the list ----
 * r3 the walk {place, end, .., +10 how many waiting, 14 each at +14, their matrices at +1E20}, r4 the view, r5 r6 the first stretch, r7 {view, smallest share, list}. The twin asks "near the eye" instead of "in the view" */
PORT_LOCAL_NS {
struct RlWait { uint32_t a, b, d, at; uint16_t len; uint8_t lv; };
inline bool rl_planes(uint32_t tree, V a, V b)   /* 00337030 with the box at hand */
{
    const V z = _mm_setzero_ps(); a = sc_w1(a); b = sc_w1(b); uint32_t st[256], k = 0, n = rd32(tree + 4);
    for (;;) {
        const V p = wk_vl(n), x = wk_mad(p, a, z), y = wk_mad(p, b, z), w = wk_sp<3>(p); const float hi = wk_f0(_mm_sub_ps(wk_sum(_mm_max_ps(x, y)), w)), lo = wk_f0(_mm_sub_ps(wk_sum(_mm_min_ps(x, y)), w)); uint32_t in = 0;
        if (!(lo > 0.0f)) { const uint32_t o = rd32(n + 16); if (hi < 0.0f) { if (o) { n = o; continue; } if (!k) return false; n = st[--k]; continue; } if (o && k < 256) st[k++] = o; }
        in = rd32(n + 20); if (!in) return true; n = in;
    }
}
inline void rl_box(const WM& m, V a, V b, V& lo, V& hi)   /* 00385700: the box that holds a turned box */
{
    const V z = _mm_setzero_ps(), sg = _mm_set1_ps(-0.0f), half = _mm_set1_ps(0.5f), mid = wk_mad(_mm_add_ps(a, b), half, z), e = _mm_sub_ps(b, mid), o = _mm_add_ps(wk_x3(m, mid), m.r[3]);
    const V x = _mm_add_ps(_mm_add_ps(wk_mad(wk_sp<0>(e), _mm_andnot_ps(sg, m.r[0]), z), wk_mad(wk_sp<1>(e), _mm_andnot_ps(sg, m.r[1]), z)), wk_mad(wk_sp<2>(e), _mm_andnot_ps(sg, m.r[2]), z)); hi = _mm_add_ps(o, x); lo = _mm_sub_ps(o, x);
}
inline float rl_len2(V d) { return wk_f0(wk_sum(jmad(d, d, _mm_setzero_ps()))); }
template <bool NEAR> void rl_tree(ppu_context* c)
{
    const uint32_t it = wa(c, 3), view = wa(c, 4), out = wa(c, 7), T = rd32(wa(c, 2) - 0x7C38), E = rd32(view), eb = rd32(E + 0x2E0), dist = rd32(T - 0x7FC0), S = it + 0x10, big = rd32(out); JFrame f(c, 0x470);
    const V z = _mm_setzero_ps(), eye = ldg(eb + 0x9B0), eye2 = ldg(big + 0x9B0), reach = NEAR ? ldg(rd32(rd32(wa(c, 2) - 0x7F50) - 0x7FF0)) : z; const float flat = rdf(rd32(T - 0x7FBC)), wide = rdf(eb + 0x2A8), least = rdf(out + 4);
    alignas(16) uint8_t bits[16]; memcpy(bits, vm_base + (rd32(T - 0x7FC4) & ~15u), 16);
    static thread_local WM M[384]; static thread_local RlWait W[384]; uint32_t n = rd32(S), lo = 384, hi = 0; if (n > 380) { (NEAR ? func_004B6068 : func_004B72B0)(c); drain(c); return; }
    for (uint32_t i = 0; i < n; i++) { const uint32_t e = S + 4 + i * 0x14; W[i] = { rd32(e), rd32(e + 4), rd32(e + 8), rd32(e + 12), (uint16_t)rd16(e + 16), (uint8_t)rd8(e + 18) }; M[i] = wk_m4(S + 0x1E10 + i * 64); }
    WM m = { { _mm_setr_ps(1, 0, 0, 0), _mm_setr_ps(0, 1, 0, 0), _mm_setr_ps(0, 0, 1, 0), _mm_setr_ps(0, 0, 0, 1) } }; uint32_t a = 0, b = 0, d = 0, cur = rd32(it), end = rd32(it + 4); uint8_t lv = 7; bool popped = false;
    const auto push = [&](uint32_t len, uint32_t at, uint8_t l) { if (!(uint16_t)len || n >= 384) return; W[n] = { a, b, d, at, (uint16_t)len, l }; M[n] = m; if (n < lo) lo = n; if (n + 1 > hi) hi = n + 1; n++; tr_pre(at); };
    const auto near_ = [&](V p, uint32_t l) { V q = _mm_sub_ps(_mm_add_ps(wk_x3(m, p), m.r[3]), eye); q = _mm_blend_ps(q, jmad(wk_sp<2>(q), _mm_set1_ps(flat), z), 4); const float r = rdf(dist + 4 * l + 4) * wide; return r * r + 0.0f > rl_len2(q); };
    const auto small_ = [&](uint32_t p) { return jmad(_mm_cvtepi32_ps(_mm_setr_epi32((int16_t)dr16(p + 2), (int16_t)dr16(p + 4), (int16_t)dr16(p + 6), 0)), _mm_set1_ps(4.0f), z); };
    const auto point = [&](uint32_t p) { return _mm_setr_ps(rdf(p + 8), rdf(p + 12), rdf(p + 16), 0); };
    const auto sees = [&](uint32_t p) {
        const uint8_t* q = vm_base + p; const auto sh = [](int32_t v, uint32_t k) { return k & 32 ? 0 : (int32_t)((uint32_t)v << (k & 31)); };
        const V mid = _mm_cvtepi32_ps(_mm_setr_epi32(sh((int8_t)q[1], q[0]), sh((int8_t)q[2], q[0]), sh((int8_t)q[3], q[0]), 0)), h = _mm_cvtepi32_ps(_mm_setr_epi32(sh(q[5], q[4]), sh(q[6], q[4]), sh(q[7], q[4]), 0)); V l, g; rl_box(m, _mm_sub_ps(mid, h), _mm_add_ps(mid, h), l, g);
        if constexpr (NEAR) { const V k = _mm_sub_ps(eye, w_max(l, w_min(g, eye))); return _mm_movemask_ps(_mm_cmpgt_ps(reach, _mm_set1_ps(jlen(rl_len2(k))))) == 15; } else return rl_planes(view, l, g);
    };
    const auto shown = [&](uint32_t k) { return (bits[15 - (k >> 3 & 15)] >> (k & 7) & 1) != 0; };
    const auto rec = [&](uint32_t i) { return rd32(rd32(a) + 0x58) + (i << 6); };
    if (const uint32_t len = wa(c, 5)) push(len, wa(c, 6), 7);
    for (;;) {
        if (cur >= end) {
            if (!n) break; n--; m = M[n]; const RlWait& w = W[n]; a = w.a; b = w.b; d = w.d; cur = w.at; end = cur + w.len; lv = w.lv; popped = true; continue;
        }
        const uint32_t p = cur, op = dr8(p);
        switch (op) {
        case 0: cur += dr16(p + 2); break;
        case 1: cur += sees(p + 4) ? 12 : 12 + dr16(p + 2); break;
        case 2: if (sees(p + 4)) push(dr16(p + 2), rd32(p + 12), lv); cur += 16; break;
        case 3: cur += 12; if (dr8(p + 1) < lv && !near_(small_(p), dr8(p + 1))) cur += dr16(p + 8); break;
        case 4: if (dr8(p + 1) >= lv) push(dr16(p + 8), rd32(p + 12), lv); else if (near_(small_(p), dr8(p + 1))) push(dr16(p + 8), rd32(p + 12), (uint8_t)dr8(p + 1)); cur += 16; break;
        case 6: if (!shown(dr8(p + 0x16))) { push(dr16(p + 0x14), rd32(p + 0x10), lv); cur += 24; break; } [[fallthrough]];
        case 5: if (dr8(p + 1) >= lv) push(dr16(p + 8), rd32(p + 12), lv); else if (near_(small_(p), dr8(p + 1))) push(dr16(p + 8), rd32(p + 12), (uint8_t)dr8(p + 1)); else push(dr16(p + 0x14), rd32(p + 0x10), lv); cur += 24; break;
        case 10: {
            bool in = true;
            if (rd32(E + 0x284) & 0x20) {   /* a plane, seen from its front only: turned by the original */
                for (int i = 0; i < 4; i++) c_stv(f.b + 0x270 + 16 * i, m.r[i]); stvr(c, 2, _mm_setr_ps(rdf(p + 8), rdf(p + 12), rdf(p + 16), rdf(p + 20))); c->gpr[3] = f.b + 0x340; c->gpr[7] = f.b + 0x270; func_004B5E00(c); drain(c);
                const V q = ldg(f.b + 0x340); in = !(wk_f0(_mm_sub_ps(wk_sum(jmad(q, sc_w1(eye), z)), wk_sp<3>(q))) < rdf(T - 0x7F94));
            }
            if (in) push(dr16(p + 2), rd32(p + 4), lv); cur += 24; break; }
        case 11: {
            if (const uint32_t len = rd32(p + 8)) {
                if (n < 384) { WM w; for (int i = 0; i < 4; i++) w.r[i] = wk_x3(m, _mm_setr_ps(rdf(p + 0x18 + i * 12), rdf(p + 0x1C + i * 12), rdf(p + 0x20 + i * 12), 0)); w.r[3] = _mm_add_ps(w.r[3], m.r[3]);
                    W[n] = { rd32(p + 12), rd32(p + 16), rd32(p + 20), rd32(p + 4), (uint16_t)len, lv }; M[n] = w; if (n < lo) lo = n; if (n + 1 > hi) hi = n + 1; n++; tr_pre(rd32(p + 4)); }
            }
            cur += 0x48; break; }
        case 12: if (dr8(p + 1) >= lv) push(dr16(p + 2), rd32(p + 4), lv); else if (near_(point(p), dr8(p + 1))) push(dr16(p + 2), rd32(p + 4), (uint8_t)dr8(p + 1)); cur += 20; break;
        case 14: if (!shown(dr8(p + 0x1A))) { push(dr16(p + 0x18), rd32(p + 0x14), lv); cur += 28; break; } [[fallthrough]];
        case 13: if (dr8(p + 1) >= lv) push(dr16(p + 2), rd32(p + 4), lv); else if (near_(point(p), dr8(p + 1))) push(dr16(p + 2), rd32(p + 4), (uint8_t)dr8(p + 1)); else push(dr16(p + 0x18), rd32(p + 0x14), lv); cur += 28; break;
        default: {   /* a thing: 00193D20, how large it looks. The next two records are asked for meanwhile */
            const uint32_t i = rd32(p + 4), r = rec(i), mats = rd32(rd32(a + 4) + 0xF8); if (cur + 16 < end) { tr_pre(rec(rd32(p + 12))); if (cur + 24 < end) tr_pre(rec(rd32(p + 20))); }
            V l, g; rl_box(wk_m4(mats + ((rd32(r + 0x20) + 1) << 6)), wk_vl(r), wk_vl(r + 16), l, g);
            const float size = jlen(rl_len2(_mm_sub_ps(g, l))), far_ = jlen(rl_len2(_mm_sub_ps(eye2, wk_mad(_mm_add_ps(l, g), _mm_set1_ps(0.5f), z)))), s = jrec(far_) * size + 0.0f;
            if (least < s) {
                const uint32_t k = rd32(out + 12); if ((int32_t)rd32(out + 0x14) < (int32_t)(k + 1)) { c->gpr[3] = out + 8; c->gpr[4] = (int64_t)(int32_t)(k + 1); func_004B56E0(c); drain(c); }
                const uint32_t q = rd32(out + 8) + rd32(out + 12) * 12; wk_w32(out + 12, rd32(out + 12) + 1); c_wf(q + 8, s); wk_w32(q + 4, i); wk_w32(q, a);
            }
            cur += 8; break; }
        }
    }
    wk_w32(it, cur); if (popped) wk_w32(it + 4, end); wk_w32(S, 0);
    for (uint32_t i = lo; i < hi; i++) { const uint32_t e = S + 4 + i * 0x14; const RlWait& w = W[i]; const uint32_t t[4] = { _byteswap_ulong(w.a), _byteswap_ulong(w.b), _byteswap_ulong(w.d), _byteswap_ulong(w.at) }; fx_put(e, t, 16); vm_write16(e + 16, w.len); wk_w8(e + 18, w.lv); fx_mat(S + 0x1E10 + i * 64, M[i].r); }
}
}
static void n_4B72B0(ppu_context* c) { rl_tree<false>(c); }
static void n_4B6068(ppu_context* c) { rl_tree<true>(c); }
/* ---- 0028B960: one sound source each frame: how loud, from which side, how far, whether it starts, goes on or stops ----
 * +34 +38 near and far, +50.. moments in 1/1440 s (-14400 none), +6C loudness and where it goes (+70 by +74), +90 the voice, +94.. what came out last time, +B0 what it hangs on (bits 0-3) and its state (4-7), +B4 bits */
PORT_LOCAL_NS {
constexpr uint32_t SN_NO = (uint32_t)-14400;
inline float sn_fade(uint32_t A, uint32_t s, float d)   /* 0028A620, 0028A4A8: how loud at this distance; a bent line where asked for */
{
    const float lo = rdf(s + 0x34), r = rdf(s + 0x38) - lo; float x; if (w_gt(ldg(A + 0x4F0), _mm_set1_ps(r), 15)) x = rdf(A + (lo >= d ? 0x530 : 0x4E0)); else x = jrec(r) * (d - lo) + 0.0f;
    const float t = j0(w_max(w_min(_mm_set1_ps(1.0f - x), _mm_set1_ps(rdf(A + 0x2C4))), _mm_set1_ps(rdf(A + 0x2C0)))); const int32_t k = (int32_t)rd32(s + 0xB4) >> 29; if (!k) return t;
    const float h = (float)((double)(k == 1 ? 0.5f : -0.5f) * rdf(s + 0x78) + 0.5), g = 1.0f - h, q = g - h, v = jlen(h * h + (t * q + 0.0f)) - h, a = jrec(q) * v + 0.0f, b = (a * 2.0f + 0.0f) * g + 0.0f, e = (a * a + 0.0f) * q + 0.0f; return b - e;
}
inline float sn_walls(ppu_context* c, uint32_t T, uint32_t A, uint32_t s, float d, V ear, V at, float& dull)   /* 0028AF40: what the walls in between leave of it. Far ones are looked at every few frames only */
{
    const uint32_t kind = rd32(s + 0xB4) & 0x1C000000, W = rd32(rd32(T - 0x7F18) + 0x10000 - 0x4844); if (kind == 0x04000000) return 1.0f; if (kind == 0x08000000 && (!W || rd32(s + 0x3C) != rd32(W + 0x978))) return 1.0f;
    if (d >= rdf(s + 0x38)) return 1.0f;
    if (rd32(s + 0xB0) & 0xF0) {
        uint32_t t = rd32(T - 0x7F80); t = d > rdf(t + 4) ? t + 4 : d > rdf(t + 12) ? t + 12 : 0;
        if (t) { const int32_t every = (int32_t)rd32(t + 4), a = (int32_t)rd32(s + 0x24), b = (int32_t)rd32(rd32(T - 0x7F14) + 0x7C); const auto rest = [&](int32_t v) { return every == 0 || (v == INT32_MIN && every == -1) ? v : v % every; }; if (rest(a) != rest(b)) { dull = rdf(s + 0xA0); return rdf(s + 0x9C); } }
    }
    const V lim = ldg(A + 0x2C0), z = _mm_setzero_ps(); float left = 1.0f;
    { JFrame f(c, 0x4D0); const uint32_t H = f.b + 0xD0; for (uint32_t i = 0; i < 8; i++) { vm_write32(H + i * 0x70 + 0x60, 0); vm_write32(H + i * 0x70 + 0x5C, 0); }
      c->gpr[3] = W + 0x82C; c->gpr[4] = rd32(rd32(T - 0x7F0C)); c->gpr[9] = 8; c->gpr[10] = H; stvr(c, 2, at); stvr(c, 3, ear); func_00045AC8(c); drain(c);
      if (const int32_t n = (int32_t)c->gpr[3]; n > 0) {
          const float one = jrec(rdf(rd32(T - 0x7F00))); const V curve = ldg(rd32(T - 0x7EFC));
          for (int32_t i = 0; i < n; i++) { const float x = one * jlen(jlen2(_mm_sub_ps(ldg(H + i * 0x70 + 16), ldg(H + i * 0x70)))) + 0.0f; const V q = jmad(_mm_setr_ps(1.0f, x, x * x, 0.0f), curve, z); left = left * j0(w_max(w_min(_mm_set1_ps((j0(q) + j1(q)) + j2(q)), wk_sp<1>(lim)), wk_sp<0>(lim))) + 0.0f; }
      } }
    if (j0(lim) > left) left = j0(lim); else if (j1(lim) < left) left = j1(lim);
    dull = rd8(A + 0x610) ? 0.0f : rdf(A + 0x4E0) - left; return rd8(A + 0x611) ? 1.0f : left;
}
inline float sn_share(float v, float k) { const float x = v * k, y = x - 1.0f >= 0.0f ? 1.0f : x; return y >= 0.0f ? y : 0.0f; }
/* new settings for a voice, the library's lock being held: 004FED30 without what surrounds it */
inline void sn_set(ppu_context* c, uint32_t R, uint32_t Q, uint32_t v, uint32_t p) { so_set(R, v, p); const uint32_t F = rd32(p + 4); if (F & 1) { so_nofade(c, v, 8); so_mark(rd32(Q - 0x7F70), v); } if (F & 0x20) so_mark(rd32(Q - 0x7F6C), v); }
/* 00289FB8: its pitch (with what its coming nearer adds) and the four bytes it shares with its voice */
bool s_sn_fade;   /* main_fade.h is on: however small the step, a changed loudness is passed on */
void sn_tune(ppu_context* c, uint32_t s, uint32_t angle, float loud, float d, bool every)
{
    const uint32_t toc = wa(c, 2), T = rd32(toc - 0x7C04), A = rd32(T - 0x8000), clk = rd32(T - 0x7FC0); JFrame f(c, 0x1C0);
    if (rd32(s + 0xA4) != angle) { c->gpr[3] = rd32(s + 0x90); c->gpr[4] = angle; c->gpr[6] = 8; c->fpr[1] = rdf(clk + 8); func_005006A8(c); drain(c); }   /* 002887E0 */
    if (const float step = loud - rdf(s + 0x94); (!(fabsf(step) < rdf(T - 0x7FF0)) || (every && step != 0.0f)) && rd32(s + 0x54) == SN_NO) { c->gpr[3] = rd32(s + 0x90); c->gpr[6] = 0; c->fpr[1] = loud; c->fpr[2] = rdf(clk + 8); func_004FFD58(c); drain(c); }
    uint32_t pitch = (uint32_t)(int32_t)(int16_t)jtrunc((float)((double)rdf(s + 0xC0) * 128.0 + 0.5)); const float x = rdf(s + 0xC4), dt = rdf(clk + 8);
    if (!w_gt(ldg(A + 0x4F0), _mm_set1_ps(fabsf(x)), 15) && dt > rdf(T - 0x7F64)) {
        if (!rd8(A + 0x510)) { c_stv(A + 0x520, wk_sp<0>(ldg(rd32(T - 0x7F5C)))); wk_w8(A + 0x510, 1); }
        const int32_t w = jtrunc((jrec(dt) * (rdf(s + 0xA8) - d) + 0.0f) * rdf(A + 0x520) + 0.0f), m = (int32_t)((uint32_t)w * 0x5F4u); const int32_t hi = (int32_t)((int64_t)m * (int64_t)(int32_t)0xB0E2A261 >> 32), y = ((int32_t)((uint32_t)hi + (uint32_t)m) >> 9) - (m >> 31);   /* 004FCE48 */
        pitch += (uint32_t)jtrunc((float)y * x);
    }
    const uint32_t R = rd32(toc - 0x7584), Q = rd32(toc - 0x757C), h = rd32(s + 0x90), p = f.b + 0x80, m = rd32(s + 0xC8); uint32_t F = 1; const bool known = (int32_t)h < 0;
    if (known) {
        func_005180D8(c); drain(c); const uint32_t v = so_voice(R, h); const bool whole = v && so_whole(v);
        if (whole) {
            for (uint32_t i = 0; i < 4; i++) if (m >> i & 1) { F |= 0x10000u << i; vm_write8(p + 0x24 + i, rd8(s + 0xCC + i)); } else if (const uint8_t b = rd8(v + 0x12C + i); rd8(s + 0xCC + i) != b) wk_w8(s + 0xCC + i, b);
            vm_write32(p, 0xA8); vm_write32(p + 4, F); vm_write32(p + 0x1C, pitch); sn_set(c, R, Q, v, p);
        }
        func_005180B0(c); drain(c); if (!v || whole) return;
    }
    for (uint32_t i = 0; i < 0xA8; i += 4) vm_write32(p + i, 0); vm_write32(p, 0xA8); c->gpr[3] = h; c->gpr[4] = p; n_4FE4F8(c); if ((uint32_t)c->gpr[3] != h) return;
    for (uint32_t i = 0; i < 4; i++) if (m >> i & 1) { F |= 0x10000u << i; vm_write8(p + 0x24 + i, rd8(s + 0xCC + i)); } else wk_w8(s + 0xCC + i, rd8(p + 0x24 + i));
    vm_write32(p, 0xA8); vm_write32(p + 4, F); vm_write32(p + 0x1C, pitch); c->gpr[3] = h; c->gpr[4] = p; n_4FED30(c);
}
inline void sn_mix(ppu_context* c, uint32_t s, uint32_t T, uint32_t A, float dull, bool near_, float d)   /* 00288640: how dull the walls make it, 002884D0: how much goes to each of the four echoes */
{
    const uint32_t toc = wa(c, 2), R = rd32(toc - 0x7584), Q = rd32(toc - 0x757C), h = rd32(s + 0x90); JFrame f(c, 0x180); const uint32_t p = f.b + 0x70; const float ref = rdf(T - 0x7FF0);
    const auto clear = [&](uint32_t what) { memset(vm_base + p, 0, 0xA8); vm_write32(p, 0xA8); vm_write32(p + 4, 0x20); vm_write32(p + 0x28, what); };
    const auto one = [&] { clear(0x100); if (dull > 0.0f) { vm_write32(p + 0x94, 9); vm_write32(p + 0x98, 0x3F800000); vm_write32(p + 0x9C, jbf(j0(w_max(_mm_set1_ps(rdf(A + 0x4E0) - dull), wk_sp<0>(ldg(rd32(T - 0x7FC4))))))); vm_write32(p + 0xA0, 0); } };
    const auto two = [&] {
        clear(0x60); const uint32_t mask = rd8(s + 0xB2) & 32 ? 0 : 1u << (rd8(s + 0xB2) & 31), tab = rd32(rd32(T - 0x7FC8) + 0x140); const float mine = rdf(s + 0x84); uint32_t n = 0; if (!near_ && !(mine > ref)) return;
        for (uint32_t i = 0; i < 4; i++) {   /* 00287D08 */
            const uint32_t e = tab + i * 16, o = rd32(e); if (!o || !(rd32(o + 0x6C) & mask)) continue; float v = rdf(e + 4);
            if (mine > ref) v = sn_share(v, mine); else if (!rd8(o + 0x70)) {
                const float a = rdf(o + 0x58), b = rdf(o + 0x60), x = (d - a) / (rdf(o + 0x5C) - a), y = x - 1.0f >= 0.0f ? 1.0f : x, t = y >= 0.0f ? y : 0.0f; v = sn_share(v, (float)((double)(float)((double)t * -2.0 + 3.0) * (float)((t * t) * (rdf(o + 0x64) - b)) + b));
            }
            if (!(v > ref)) continue; if (n > 2) return; vm_write32(p + 0x84 + 4 * n, i); vm_write32(p + 0x78 + 4 * n, jbf(v)); n++;
        }
    };
    if ((int32_t)h < 0) { func_005180D8(c); drain(c); const uint32_t v = so_voice(R, h); const bool whole = v && so_whole(v); if (whole) { one(); sn_set(c, R, Q, v, p); two(); sn_set(c, R, Q, v, p); } func_005180B0(c); drain(c); if (!v || whole) return; }
    one(); c->gpr[3] = h; c->gpr[4] = p; n_4FED30(c); two(); c->gpr[3] = h; c->gpr[4] = p; n_4FED30(c);
}
}
static void n_289FB8(ppu_context* c) { sn_tune(c, wa(c, 3), wa(c, 5), (float)c->fpr[1], j0(ldv(&c->vr[2])), false); }
static void n_28B960(ppu_context* c)
{
    const uint32_t s = wa(c, 3), lm = wa(c, 4), toc = wa(c, 2), T = rd32(toc - 0x7C04); if (!s) { func_0028B960(c); drain(c); return; }
    const uint32_t A = rd32(T - 0x8000), clk = rd32(T - 0x7FC0), keep = wa(c, 7), none = rd32(T - 0x7EB0); const V ear = ldv(&c->vr[2]); const float K = 1.0f / 1440.0f, ref = rdf(T - 0x7FF0); JFrame f(c, 0x2C0); const auto now = [&] { return (int32_t)rd32(clk + 4); };
    wk_w32(s + 4, rd32(s + 4) + 1);
    if (const uint32_t t = rd32(s + 0x74); t != SN_NO) {
        if ((int32_t)t > now()) { const float n = (float)(int32_t)(t - now()) * K, a = rdf(s + 0x6C); c_wf(s + 0x6C, (float)((double)((rdf(s + 0x70) - a) / n) * rdf(clk + 8) + a)); } else { const float v = rdf(s + 0x70); c_wf(s + 0x70, v); c_wf(s + 0x6C, v); wk_w32(s + 0x74, SN_NO); }
    }
    float walls = 1.0f, fade = 0.0f, dull = 0.0f, d = 0.0f, side = 0.0f; bool placed = false; V at = _mm_setzero_ps();
    if (const int32_t on = (int32_t)(int8_t)(rd32(s + 0xB0) << 4) >> 4; on == 0 || (on >= 1 && on <= 3 && rd32(s + 0xB4) >> 23 & 1)) fade = 1.0f;
    else if (on >= 1 && on <= 3) {
        const V p = _mm_setr_ps(rdf(s + 0x28), rdf(s + 0x2C), rdf(s + 0x30), rdf(s + 0x30)); const uint32_t o = rd32(s + 0x68);
        if (on == 1) { at = p; placed = true; } else if (o && r_free(o)) {
            placed = true; if (on == 2) at = bod_mid(o); else {   /* fastened to a part of a body */
                const int32_t part = (int16_t)rd16(s + 0xB0); jvcall(c, o, 8); const int32_t k = (int32_t)rd32((uint32_t)c->gpr[3] + 4); uint32_t M;
                if (k <= 3 || k > 0x68) { M = f.b + 0x1A0; c->gpr[3] = M; c->gpr[4] = o; func_003576C8(c); drain(c); } else M = rd32(o + 0xF8) + ((uint32_t)(part + 1) << 6); at = _mm_add_ps(wk_x3(wk_m4(M), p), ldg(M + 48));
            }
        }
    }
    if (placed) { const V q = _mm_add_ps(wk_x3(wk_m4(lm), at), ldg(lm + 48)); d = jlen(jlen2(q)); side = rl_atan2(0.0f - j1(q), j0(q)); fade = sn_fade(A, s, d); walls = sn_walls(c, T, A, s, d, ear, at, dull); }
    const float loud = j0(w_max(w_min(_mm_set1_ps((rdf(s + 0x6C) * fade + 0.0f) * walls + 0.0f), _mm_set1_ps(1.0f)), _mm_setzero_ps())); const bool heard = loud > ref;
    int32_t angle = jtrunc(side * rdf(T - 0x7FA8)) % 360; if (angle < 0) angle += 360; if (keep) c_wf(s + 0xA8, d);
    const auto state = [&] { return (int32_t)(int8_t)rd32(s + 0xB0) >> 4; }; const auto flag = [&] { return (rd32(s + 0xB4) >> 25 & 1) != 0; }; const auto to = [&](int32_t w) { c->gpr[3] = s; c->gpr[4] = (int64_t)w; c->gpr[5] = f.b + 0x80; func_00289CD0(c); drain(c); };
    const auto settle = [&] { if (!flag()) { const int32_t t = state(); if (t == 0 || t == 2) to(5); } }; const auto drop = [&] { if (const uint32_t n = rd16(none)) { vm_write16(none, (uint16_t)(n - 1)); if (n == 1 && none) { c->gpr[3] = none; func_003621E0(c); drain(c); } } };
    const auto sound = [&](uint32_t slot) { c->gpr[3] = s; c->gpr[5] = (uint32_t)angle; c->fpr[1] = loud; stvr(c, 2, _mm_set1_ps(d)); jvcall(c, s, slot); };
    const auto leave = [&] { const uint32_t n = rd32(s + 4) - 1; wk_w32(s + 4, n); if (!n) { c->gpr[3] = s; func_0004E658(c); drain(c); } };
    for (;;) {
        const int32_t st = state(); vm_write32(f.b + 0x80, none);
        switch (st) {
        case 0: if ((int32_t)rd32(s + 0x60) > now()) { if (rd32(s + 0x50) != SN_NO) { to(3); settle(); } break; } [[fallthrough]];
        case 2: {
            if (rd32(s + 0x50) != SN_NO) { to(3); settle(); break; } const bool fl = flag(); if (fl && rd32(s + 0x5C) != SN_NO) { to(4); settle(); break; }
            if (heard || !(fl || (rd32(s + 0xB0) & 15) == 4)) {
                c->gpr[3] = s; c->gpr[4] = heard; func_0028AD70(c); drain(c);
                if (!(uint8_t)c->gpr[3]) { sound(0x10); const uint32_t v = (uint32_t)c->gpr[3]; wk_w32(s + 0x90, v); to(v ? 1 : 4); settle(); break; } if (!flag()) { to(4); settle(); break; }
            }
            to(2); settle(); break; }
        case 1: {
            if (flag()) { if (rd32(s + 0x5C) != SN_NO && rd32(s + 0x50) == SN_NO) { to(4); break; } if (!heard) { to(rd32(s + 0x50) != SN_NO ? 3 : 2); break; } }
            const uint32_t h = rd32(s + 0x90); if (!h || !so_voice(rd32(toc - 0x7584), h)) { to(flag() && rd32(s + 0x50) == SN_NO ? 5 : 3); break; }
            if (c_fn(s, 0x14) == PGM(0x289FB8)) sn_tune(c, s, (uint32_t)angle, loud, d, s_sn_fade); else sound(0x14);
            sn_mix(c, s, T, A, dull, placed, d);
            if (const uint32_t t = rd32(s + 0x5C); t != SN_NO && !((float)(int32_t)((uint32_t)now() - t) * K < 10.0f)) { to(5); break; } if (const uint32_t t = rd32(s + 0x50); t != SN_NO && !((float)(int32_t)((uint32_t)now() - t) * K < 20.0f)) { to(5); break; }
            if (rd32(s + 0x54) == SN_NO || (int32_t)rd32(s + 0x58) > now()) break; const uint32_t v = rd32(s + 0x90); if (!v) { to(5); break; }
            c->gpr[3] = v; c->gpr[4] = f.b + 0x180; func_004FF150(c); drain(c); to(rd32(s + 0x90) != (uint32_t)c->gpr[3] || rdf(f.b + 0x188) > ref ? 5 : 3); break; }
        case 3: case 4: case 5: to(-1); drop(); leave(); return;
        default: break;
        }
        drop(); if (state() == st) break;
    }
    wk_w32(s + 0xB4, (rd32(s + 0xB4) & ~0x200000u) | (uint32_t)heard << 21); c_wf(s + 0xA8, d); c_wf(s + 0x98, fade); c_wf(s + 0x9C, walls); c_wf(s + 0xA0, dull); c_wf(s + 0x94, loud); wk_w32(s + 0xA4, (uint32_t)angle); leave();
}
/* ---- 0034CE38: a cloud of small flat pictures (glows, marks): each one's age, size and colour, then all of a kind drawn together (00347780) ----
 * the cloud: +14 its kinds' settings (0x60 bytes each: a stretch of time while it lives, one while it dies, two wobbles, +38 for whom, +3C how far, +40 depth, +50 +51 switches), +A0 the pictures (0x44 bytes each), +B0 which list for which size, +C0 the lists */
static void n_362588(ppu_context* c); static void n_362820(ppu_context* c);
PORT_LOCAL_NS {
inline V gl_bytes(uint32_t a, float inv) { const uint32_t w = rd32(a); return jmad(_mm_set1_ps(inv), _mm_setr_ps((float)(w >> 24), (float)(w >> 16 & 255), (float)(w >> 8 & 255), (float)(w & 255)), _mm_setzero_ps()); }
void gl_kind(ppu_context* c, uint32_t K, uint32_t to, uint32_t recs, uint32_t B, float depth, uint32_t T)   /* 00347780 */
{
    if (!rd32(B + 4)) return; JFrame f(c, 0xD0); c->gpr[3] = K; func_003476F0(c); drain(c); const uint32_t how = (uint32_t)c->gpr[3]; if (!how) return;
    const uint32_t n = rd32(B + 4); wk_w32(K + 0x10, n); c->gpr[3] = rd32(T - 0x7FE4); c->gpr[4] = (int64_t)(int32_t)(n * 0x34); func_003465D0(c); drain(c); const uint32_t P = (uint32_t)c->gpr[3], L = rd32(B); wk_w32(K + 0x14, P);
    for (uint32_t i = 0; (int32_t)i < (int32_t)n; i++) { alignas(16) uint8_t t[0x34]; memcpy(t, vm_base + recs + dr16(L + i * 2) * 0x34, 0x34); fx_put(P + i * 0x34, t, 0x34); }
    const float R = rdf(rd32(T - 0x7F60)), x = depth > R ? R : depth + R >= 0.0f ? depth : -R; c->gpr[3] = to; c->gpr[4] = how; c->gpr[5] = (uint32_t)((int64_t)(double)((rdf(T - 0x7F5C) / (R + R)) * (x + R)) + 1); c->gpr[6] = rd32(K + 0xC); c->gpr[7] = 0; c->gpr[8] = K; jvcall(c, to, 0x54);
}
}
static void n_34CE38(ppu_context* c)
{
    const uint32_t O = wa(c, 3), to = wa(c, 4), T = rd32(wa(c, 2) - 0x7AFC), S = rd32(T - 0x7FE4), cam = rd32(S + 0x17E4), heap = rd32(T - 0x7FD8); JFrame f(c, 0x610); const V z = _mm_setzero_ps(), one = _mm_set1_ps(1.0f);
    float reach = j0(ldg(rd32(T - 0x7EC0))), unit = j0(ldg(rd32(T - 0x7EBC))), turn = 0.0f; V eye = z; uint32_t whose = ~0u; bool top = false, bylevel = true;
    if (cam) {
        eye = ldg(cam + 0x2C0); whose = rd32(rd32(cam + 0x14) + 0xC); reach = rdf(cam + 0x2E8) * rdf(cam + 0x2D0); c->gpr[3] = cam; func_00346830(c); drain(c); unit = (float)c->fpr[1]; c->gpr[3] = cam; func_0034CDD0(c); drain(c); turn = (float)c->fpr[1];
        top = rd8(cam + 0x2EC) != 0; bylevel = top;
    }
    const uint32_t clock = rd32(rd32(T - 0x8000) + 0x24), kinds = rd32(O + 0x14); const float inv = jrec(j0(ldg(rd32(T - 0x7EB4)))), tick = rdf(T - 0x7EAC), since = (float)(int32_t)(clock - rd32(O + 0xDC)) * tick, late = rdf(T - 0x7EA0), tiny = rdf(T - 0x7E90), step = rdf(T - 0x7E88);
    const bool pull = reach >= 0.0f; const V all = gl_bytes(O + 0xD8, inv), lim = ldg(S + 0x1A50); const float low = j0(lim), high = j1(lim), wide = rdf(S + 0x17E0);
    const auto keep = [&](float x) { return j0(w_max(w_min(_mm_set1_ps(x), _mm_set1_ps(high)), _mm_set1_ps(low))); };
    c->gpr[3] = heap; n_362588(c); const uint32_t pics = O + 0xA0, sets = O + 0xC0, room = rd32(pics + 4), m = rd32(sets + 4);
    const uint32_t recs = fx_alloc(c, heap, room * 0x34, 16), B = fx_alloc(c, heap, m * 0x250, 16); for (uint32_t j = 0; (int32_t)j < (int32_t)m; j++) { wk_w32(B + j * 0x250, B + j * 0x250 + 0x10); wk_w32(B + j * 0x250 + 4, 0); }
    const uint32_t D = fx_alloc(c, heap, m * 4, 16); for (uint32_t j = 0; (int32_t)j < (int32_t)m; j++) wk_w32(D + j * 4, 0);
    const uint32_t a0 = f.b + 0x1B0, a1 = f.b + 0x1C0, a2 = f.b + 0x1D0; vm_write32(a0, B); vm_write32(a0 + 4, m); vm_write32(a0 + 8, 5); vm_write32(a0 + 12, m); vm_write32(a1, recs); vm_write32(a1 + 8, 5); vm_write32(a1 + 12, room); vm_write32(a2, D); vm_write32(a2 + 4, m); vm_write32(a2 + 8, 5); vm_write32(a2 + 12, m);
    uint32_t made = 0; int32_t last = -1; const uint32_t base = rd32(sets);
    for (uint32_t i = 0; (int32_t)i < (int32_t)rd32(pics + 4); i++) {
        const uint32_t e = rd32(pics) + i * 0x44, bits = rd8(e + 0x40); tr_pre(e + 0x88); tr_pre(e + 0xC4); if (bits & 8) continue;
        const uint32_t t = rd32(kinds + 0x100) + rd8(e + 0x41) * 0x60u; const bool dying = (bits & 4) != 0; const uint32_t r = dying ? t + 12 : t; V col = jmad(gl_bytes(e + 0x2C, inv), all, z); float size = rdf(e + 0x20), alpha = _mm_cvtss_f32(wk_sp<3>(col));
        const float age = (float)((double)(float)(int32_t)(clock - rd32(e + 0x34)) * tick + late), len = rdf(r + 8);
        if (len > age) { float p = jrec(len) * age + 0.0f; p = j0(w_min(_mm_set1_ps(p), one)); if (!dying) p = 1.0f - p; alpha = (rdf(r) - alpha) * p + alpha; size = (rdf(r + 4) - size) * p + size; }
        else if (dying) { c->gpr[3] = O; c->gpr[4] = e; func_0034A358(c); drain(c); continue; }
        last = (int32_t)i; if (const uint32_t w = rd32(t + 0x38); w != ~0u && w != whose) continue;
        uint32_t lv = 0;
        if (bylevel) {   /* above or below the eye */
            const float d = rdf(e + 8) - j2(eye); const uint32_t was = rd32(e + 0x38); uint32_t now = was;
            if (was == 1) { if (d < rdf(T - 0x7E54)) now = 2; else if (d < rdf(T - 0x7E44)) now = 0; } else if (was == 2) { if (d > rdf(T - 0x7E4C)) now = 1; else if (d > rdf(T - 0x7E3C)) now = 0; } else if (!was) { if (d < rdf(T - 0x7E54)) now = 2; else if (d > rdf(T - 0x7E4C)) now = 1; }
            if (now != was) wk_w32(e + 0x38, now); lv = now;
        }
        const uint32_t slot = rd32(rd32(O + 0xB0) + rd8(e + 0x41) * 12u + lv * 4); if (!slot) continue;
        V at = _mm_setr_ps(rdf(e), rdf(e + 4), rdf(e + 8), rdf(e + 8)); const float nearest = rdf(e + 0x24), farthest = rdf(t + 0x3C); const bool range = top && (!(nearest < 0.0f) || !(farthest < 0.0f)), pulled = pull && rd8(t + 0x50);
        if (range || pulled) {
            const V from = _mm_blend_ps(eye, at, 4), d = _mm_sub_ps(at, from); const float l = jlen(jlen2(d));
            if (range && ((!(farthest < 0.0f) && l > farthest) || (!(nearest < 0.0f) && l < nearest))) continue;
            if (pulled) { const float a = j0(w_min(_mm_set1_ps(l), _mm_set1_ps(reach))), b = j0(w_max(_mm_set1_ps(l), wk_sp<0>(ldg(rd32(T - 0x7E94))))); at = jmad(_mm_set1_ps(jrec(b) * a + 0.0f), d, from); }
        }
        const auto wobble = [&](uint32_t w, float v) {
            const float q = rdf(w + 4); if (q < tiny) return v; const float per = rdf(w + 8), x = (float)((double)(float)rd8(e + 0x42) * (double)(per * step) + since); float y;
            if (jfin(x) && jfin(per) && per != 0.0f) y = fmodf(x, per); else { c->fpr[1] = x; c->fpr[2] = per; func_004447C0(c); drain(c); y = (float)c->fpr[1]; }
            const float k = (0.5f - fabsf(0.5f - keep(y / q))) * 2.0f + 0.0f; return (rdf(w) - v) * k + v;
        };
        alpha = keep(wobble(t + 0x18, alpha)); size = wobble(t + 0x24, size); col = _mm_blend_ps(col, _mm_set1_ps(alpha), 8);
        const float sz = size * (rd8(t + 0x51) ? j0(ldg(rd32(T - 0x7EBC))) : unit) + 0.0f, depth = rdf(t + 0x40); float s, co; jsincos(bits & 2 ? rdf(e + 0x28) : turn, s, co); s = s + 0.0f; const float k = 1.0f - co;
        const float r0 = (0.0f * k + co) * sz + 0.0f, r1 = (0.0f * k + s) * sz + 0.0f, r2 = (0.0f * k + (0.0f - s)) * sz + 0.0f, r3 = (k + co) * sz + 0.0f, o = (0.0f * k + 0.0f) * sz + 0.0f;
        const V where = _mm_setr_ps(((j0(at) * wide + 0.0f) + j1(at) * 0.0f) + j2(at) * 0.0f, ((j0(at) * 0.0f + 0.0f) + j1(at) * wide) + j2(at) * 0.0f, 0, 0), b = _mm_add_ps(jmad(col, _mm_set1_ps(255.0f), z), _mm_set1_ps(0.5f));
        alignas(16) uint8_t out[0x40]; _mm_store_si128((__m128i*)out, wk_be(_mm_setr_ps(r0, r2, o, j0(where)))); _mm_store_si128((__m128i*)(out + 16), wk_be(_mm_setr_ps(r1, r0, o, j1(where)))); _mm_store_si128((__m128i*)(out + 32), wk_be(_mm_setr_ps(o, o, r3, depth)));
        alignas(16) float cb[4]; _mm_store_ps(cb, b); for (int q = 0; q < 4; q++) out[0x30 + q] = (uint8_t)(int64_t)cb[q]; const uint32_t id = made++; fx_put(recs + id * 0x34, out, 0x34);
        const uint32_t j = (uint32_t)((int32_t)(slot - base) >> 3) * 0xAAAAAAABu, b0 = B + j * 0x250, n = rd32(b0 + 4); vm_write16(rd32(b0) + n * 2, (uint16_t)id); wk_w32(b0 + 4, n + 1); c_wf(D + j * 4, depth);
    }
    vm_write32(a1 + 4, made); c->gpr[3] = pics; c->gpr[4] = (int64_t)((int32_t)room > 0 ? last + 1 : 0); func_004D0D40(c); drain(c);
    { const uint32_t n = rd32(pics + 4), was = rd32(O + 0xD0); wk_w32(O + 0xD0, (int32_t)was > (int32_t)n ? n : was); }
    for (uint32_t j = 0; (int32_t)j < (int32_t)rd32(sets + 4); j++) gl_kind(c, rd32(sets) + j * 0x18, to, recs, B + j * 0x250, rdf(D + j * 4), T);
    c->gpr[3] = a2; func_0046EFB8(c); drain(c); c->gpr[3] = a1; func_004CF448(c); drain(c); c->gpr[3] = a0; func_004D0238(c); drain(c); c->gpr[3] = heap; n_362820(c);
}
/* ---- 00449FC0, 0044A5A8: the game's sort for anything. The same steps as the original (wk_sort in main_walk.h, plus the heap it falls back to), so things that are equal end up in the same places.
 * What is compared is read once per thing instead of twice per comparison, and the things themselves move once, at the end ---- */
PORT_LOCAL_NS {
template <class Q, class F> void rs_mid(Q& a, Q& b, Q& d, F cmp) { if (cmp(b.k, a.k) < 0) std::swap(a, b); if (cmp(d.k, b.k) < 0) std::swap(b, d); if (cmp(b.k, a.k) < 0) std::swap(a, b); }
template <class Q, class F> void rs_sift(Q* a, uint32_t h, uint32_t n, F cmp)   /* 00449B88 */
{
    const uint32_t top = h; uint32_t k = 2 * h + 2; if (k > n) return;
    do { if (n == k || cmp(a[k].k, a[k - 1].k) < 0) k--; std::swap(a[h], a[k]); h = k; k = 2 * h + 2; } while (n >= k);
    while (top < h) { const uint32_t p = (h - 1) >> 1; if (!(cmp(a[h].k, a[p].k) > 0)) return; std::swap(a[p], a[h]); h = p; }
}
template <class Q, class F> void rs_sort(Q* a, uint32_t n, uint32_t limit, F cmp)
{
    while (n > 32) {
        if (!limit) { for (uint32_t i = n >> 1; i; i--) rs_sift(a, i - 1, n, cmp); do { n--; std::swap(a[0], a[n]); rs_sift(a, 0, n, cmp); } while (n != 1); return; }
        Q *end = a + n, *last = end - 1, *mid = a + (n >> 1);
        if (last - a > 40) { const uint32_t s = ((uint32_t)(last - a) >> 3) + 1; rs_mid(a[0], a[s], a[2 * s], cmp); rs_mid(mid[-(ptrdiff_t)s], mid[0], mid[s], cmp); rs_mid(last[-(ptrdiff_t)(2 * s)], last[-(ptrdiff_t)s], last[0], cmp); rs_mid(a[s], mid[0], last[-(ptrdiff_t)s], cmp); } else rs_mid(a[0], mid[0], last[0], cmp);
        Q *p = mid, *q = mid + 1; while (p > a && !cmp(p[-1].k, p[0].k)) p--; while (q < end && !cmp(q->k, p->k)) q++;
        Q *u = q, *l = p;
        for (;;) {
            bool down = u >= end;
            while (!down) { const int32_t r = cmp(p->k, u->k); if (r > 0) { down = true; break; } if (!r) { std::swap(*q, *u); q++; } u++; down = u >= end; }
            while (l > a) { const int32_t r = cmp(l[-1].k, p->k); if (r > 0) break; if (!r) { p--; std::swap(*p, l[-1]); } l--; }
            const auto turn = [](Q& x, Q& y, Q& w) { const Q t = x; x = w; w = y; y = t; };
            if (l == a) { if (u == end) break; if (q == u) std::swap(*q, *p); else turn(*u, *p, *q); u++; p++; q++; l = a; }
            else if (u == end) { l--; p--; q--; if (l == p) std::swap(*p, *q); else turn(*l, *q, *p); }
            else { l--; std::swap(*u, *l); u++; }
        }
        const uint32_t nl = (uint32_t)(p - a), nr = (uint32_t)(end - q); limit = (limit >> 1) + (limit >> 2);
        if (nl > nr) { rs_sort(q, nr, limit, cmp); n = nl; } else { rs_sort(a, nl, limit, cmp); a = q; n = nr; }
    }
    for (uint32_t i = 1; i < n; i++) { const Q t = a[i]; uint32_t j = i; if (cmp(t.k, a[0].k) < 0) j = 0; else while (cmp(t.k, a[j - 1].k) < 0) j--; if (j != i) { memmove(a + j + 1, a + j, (i - j) * sizeof(Q)); a[j] = t; } }
}
/* key(ea) reads what is compared of the thing at ea */
template <class G, class F> bool rs_run(uint32_t base, uint32_t n, uint32_t limit, uint32_t size, G key, F cmp)
{
    struct Q { decltype(key(0u)) k; uint32_t i; }; static thread_local Q q[2048]; for (uint32_t i = 0; i < n; i++) { q[i].k = key(base + i * size); q[i].i = i; }
    rs_sort(q, n, limit, cmp); uint32_t a = 0, b = n; while (a < n && q[a].i == a) a++; if (a == n) return true; while (q[b - 1].i == b - 1) b--;
    static thread_local uint8_t was[0x20000]; const uint32_t len = (b - a) * size; if (len > 0x10000) return false; uint8_t* now = was + 0x10000; memcpy(was, vm_base + base + a * size, len);
    for (uint32_t i = a; i < b; i++) { uint8_t* d = now + (i - a) * size; const uint8_t* s = was + (q[i].i - a) * size; if (size == 4) memcpy(d, s, 4); else if (size == 8) memcpy(d, s, 8); else memcpy(d, s, size); }
    fx_put(base + a * size, now, len); return true;
}
struct RsK4 { int32_t v[4]; }; struct RsPart { uint32_t none, order, three, two; float f; int32_t id; };
bool rs_go(uint32_t base, uint32_t n, uint32_t limit, uint32_t size, uint32_t how)
{
    if (n < 2) return true; if (n > 2048 || !size || size > 64 || (size | base) & 3) return false; const uint32_t fn = rd32(how); if (n <= 32 && !limit) limit = 1;
    const auto num = [](int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }; const auto less = [](float a, float b) { return a < b ? -1 : 1; }; const auto f = [&](uint32_t at) { return rs_run(base, n, limit, size, [=](uint32_t e) { return rdf(e + at); }, less); };
    switch (fn) {
    case PGM(0x48B510): return rs_run(base, n, limit, size, [](uint32_t e) { return rd32(e); }, [](uint32_t a, uint32_t b) { return a < b ? -1 : (int)(a != b); });
    case PGM(0x495130): return f(16);
    case PGM(0x1D3350): return f(4);
    case PGM(0x1B4D00): return f(8);
    case PGM(0x1D3798): return rs_run(base, n, limit, size, [](uint32_t e) { return rdf(rd32(e) + 8); }, less);
    case PGM(0x4B5410): return rs_run(base, n, limit, size, [](uint32_t e) { return rdf(e + 8); }, [](float a, float b) { return a < b ? 1 : -1; });
    case PGM(0x205D90): return rs_run(base, n, limit, size, [](uint32_t e) { return (int32_t)rd32(rd32(rd32(e) + 0xA8) + 0x150); }, num);
    case PGM(0x28EA60): return rs_run(base, n, limit, size, [](uint32_t e) { return (int32_t)rd32(rd32(e) + 16); }, [](int32_t a, int32_t b) { return (int32_t)((uint32_t)b - (uint32_t)a); });
    case PGM(0x1D3318): return rs_run(base, n, limit, size, [](uint32_t e) { return rd32(e); }, [](uint32_t a, uint32_t b) { const int32_t d = (int16_t)(a >> 16) - (int16_t)(b >> 16); return d ? d : (int16_t)a - (int16_t)b; });
    case PGM(0x1D3758): { struct K { int32_t h; float f; }; return rs_run(base, n, limit, size, [](uint32_t e) { return K{ (int16_t)rd16(e), rdf(e + 4) }; }, [](const K& a, const K& b) { return a.h != b.h ? a.h - b.h : a.f < b.f ? -1 : 1; }); }
    case PGM(0x0B0608): return rs_run(base, n, limit, size, [](uint32_t p) { const uint32_t e = rd32(p), m = rd32(e); return RsK4{ { (int32_t)rd32(m + 0x324), (int32_t)rd32(e + 4), (int32_t)rd32(m + 0x328), (int32_t)rd32(m + 0x32C) } }; }, [=](const RsK4& a, const RsK4& b) { for (int i = 0; i < 4; i++) if (const int32_t d = num(a.v[i], b.v[i])) return d; return 0; });
    case PGM(0x310AA8): return rs_run(base, n, limit, size, [](uint32_t e) { return RsK4{ { (int32_t)rd32(rd32(e + 12) + 12), (int32_t)rd32(e + 16), (int32_t)rd32(e + 20), 0 } }; }, [=](const RsK4& a, const RsK4& b) { for (int i = 0; i < 3; i++) if (const int32_t d = num(a.v[i], b.v[i])) return d; return 0; });
    case PGM(0x0FFE78): return rs_run(base, n, limit, size, [](uint32_t p) { const uint32_t e = rd32(p); return RsK4{ { rd32(e + 0x2C) == 0, (int32_t)rd32(e + 0x3C), (int32_t)rd32(e + 0x70), (int32_t)rd32(e + 0x34) } }; }, [=](const RsK4& a, const RsK4& b) { if (a.v[0] != b.v[0]) return a.v[0] ? -1 : 1; for (int i = 1; i < 4; i++) if (const int32_t d = num(a.v[i], b.v[i])) return d; return 0; });
    case PGM(0x12A4B0): return rs_run(base, n, limit, size, [](uint32_t p) { const uint32_t e = rd32(p), k = rd32(e + 0x18); return RsPart{ rd32(e + 0x1C) == ~0u, rd8(e + 0x2C), k == 3, k == 2 || k == 4, rdf(e + 0x24), (int32_t)rd32(e + 0x14) }; },   /* 0012A360 */
        [=](const RsPart& a, const RsPart& b) { if (a.none != b.none) return b.none ? -1 : 1; if (a.order != b.order) return (int32_t)(b.order - a.order); if (a.f != b.f) return a.f < b.f ? -1 : 1; if (a.three != b.three) return a.three ? 1 : -1; if (a.two != b.two) return a.two ? -1 : 1; return num(a.id, b.id); });
    }
    return false;
}
}
static void n_449FC0(ppu_context* c) { if (!rs_go(wa(c, 3), wa(c, 4), wa(c, 5), wa(c, 6), wa(c, 7))) { func_00449FC0(c); drain(c); } }
/* ---- 002B9E80: which of a set's entries (0x88 bytes each) suit who asks, r4: r5 gets their numbers. An entry lists what must be there, what must not, a distance, a value's range, a direction.
 * The questions only read, so the cheap ones come first here; the last one (a thing the entry points at) keeps notes and comes last, as in the original ---- */
PORT_LOCAL_NS {
inline bool bk_in(uint32_t list, uint32_t v) { const int32_t n = (int32_t)rd32(list + 4); if (n <= 0) return false; const uint32_t p = rd32(list); for (int32_t i = 0; i < n; i++) if (rd32(p + 4 * i) == v) return true; return false; }   /* 0046E048, 0048A1A0 */
inline uint32_t bk_find(ppu_context* c, uint32_t E, uint32_t who, uint32_t kind)   /* 002B72F8: the nearest object of a class, or any */
{
    if (kind == ~0u) return 0; const uint32_t q = rd32(rd32(who + 0x14) + 0x20), root = q ? rd32(q) : 0; JFrame f(c, 0x90); uint32_t r = 0;
    for (int i = 0; i < 2 && !r; i++) { c->gpr[3] = rd32(E - 0x7FDC); c->gpr[4] = 4 + i; c->gpr[5] = kind; c->gpr[6] = i ? 0 : who; c->gpr[7] = i ? 0 : root; c->gpr[8] = 1; c->gpr[9] = f.b + 0x70; n_0F0990(c); if ((uint32_t)c->gpr[3]) r = rd32(f.b + 0x70); }
    return r && rd32(r) == 0x200 ? r : 0;
}
void bk_note(ppu_context* c, uint32_t E, uint32_t rec)   /* 002B90C0: what stands nearest to the thing, looked up again once it has moved */
{
    const uint32_t o = rd32(rec + 4); if (!o) return; const V p = bod_mid(o);
    if (rd8(rec + 12)) { const V d = _mm_sub_ps(p, ldg(rec + 16)); if (!(jlen2(d) < 1.0f)) {} else return; }
    wk_w8(rec + 12, 1); c_stv(rec + 16, p); c->gpr[3] = rd32(E - 0x7F90); c->gpr[7] = 0xFFFFFFFFFFFFFFFFull; stvr(c, 2, p); func_001D7E50_nat(c); drain(c);
    const uint32_t now = (uint32_t)c->gpr[3], old = rd32(rec + 8); if (now == old) return;
    if (old) ls_call(c, func_0037CA98, old + 8, rec + 8);
    wk_w32(rec + 8, now); if (now) ls_call(c, func_0037CC78, now + 8, rec + 8);
}
}
static void n_2B9E80(ppu_context* c)
{
    const uint32_t S = wa(c, 3), who = wa(c, 4), out = wa(c, 5), E = rd32(wa(c, 2) - 0x7BC0); const V z = _mm_setzero_ps(); JFrame f(c, 0x200);
    const int32_t zone = (int32_t)rd32(rd32(who + 0x14) + 0x204); const uint32_t mood = c_vcall(c, who, 0x138); uint32_t act = ~0u;
    if (const uint32_t a = rd32(who + 0x254)) if (const uint32_t n = rd32(a + 0x14)) act = rd32(rd32(rd32(a + 0x10) + 4 * n - 4) + 12);   /* 002811D8 */
    const V at = bod_mid(who); { const uint32_t k = rd32(rd32(E - 0x7FD4) + 4); if ((int32_t)k > (int32_t)rd32(S + 0x140)) { const V p = bod_mid(S); c_stv(S + 0x150, p); wk_w32(S + 0x140, k + 0x48); } }   /* 002B7078 */
    const uint32_t set = rd32(S + 0x14), n = rd32(set + 0x94); const V d = _mm_sub_ps(at, ldg(S + 0x150)); const float far_ = jlen((j0(d) * j0(d) + 0.0f) + (j1(d) * j1(d) + 0.0f));
    V look = ldg(who + 0xD0); { const float l = jlen2(look); look = l > 1e-30f ? jmad(look, _mm_set1_ps(jrsq(l)), z) : _mm_setr_ps(0, 0, 1, 0); }
    const bool alone = sc_kind(c, who) == 10; const uint32_t mine = rd32(who + 0x628), have = rd32(S + 0x100), tab = rd32(S + 0xFC); uint32_t own[3]; for (uint32_t k = 0; k < 3; k++) { own[k] = rd32(who + 0x350 + 4 * k); if (own[k]) own[k] += 0x88; }
    const auto any = [&](uint32_t item) { for (uint32_t k = 0; k < 3; k++) if (own[k] && bk_in(own[k], item)) return true; return false; };
    for (uint32_t i = 0; (int32_t)i < (int32_t)n; i++) {
        const uint32_t e = rd32(set + 0x90) + i * 0x88; w_pre(e + 0x110); if (const uint32_t k = rd32(e + 0x7C); k != ~0u && k != (uint32_t)zone) continue;
        if ((int32_t)rd32(e + 0x14) > 0 && !bk_in(e + 0x10, mood)) continue;
        if ((int32_t)rd32(e + 0x24) > 0 && !bk_in(e + 0x20, act)) continue;
        if (bk_in(e + 0x18, mood) || bk_in(e + 0x28, act)) continue;
        if (const uint32_t k = rd32(e + 0x74); k != ~0u) { const float v = k > 1 ? rdf(rd32(wa(c, 2) - 0x7BC4) - 0x7FFC) : rdf(who + 0xB14 + 4 * k); if (!(v >= rdf(e + 0x48)) || !(rdf(e + 0x4C) >= v)) continue; }
        if (!alone) {
            const int32_t w = (int32_t)rd32(e + 4), o = (int32_t)rd32(e + 12); bool ok = w <= 0; const uint32_t wp = rd32(e), op = rd32(e + 8);
            for (int32_t j = 0; j < w && !ok; j++) ok = any(rd32(wp + 4 * j));
            for (int32_t j = 0; j < o && ok; j++) ok = !any(rd32(op + 4 * j));
            if (!ok) continue;
        }
        if (!(far_ >= rdf(e + 0x30)) || !(rdf(e + 0x34) >= far_)) if (const uint32_t o = (int32_t)have > (int32_t)i ? rd32(tab + 4 * i) : bk_find(c, E, S, rd32(e + 0x60)); o && !rd32(o + 0x6C)) continue;
        if (const uint32_t k = rd32(e + 0x68); k != ~0u) {
            const int32_t m = (int32_t)rd32(S + 0xF0); uint32_t r = rd32(S + 0xEC); int32_t j = 0; while (j < m && rd32(r) != k) j++, r += 0x20; if (j >= m) continue;
            const uint32_t o = rd32(r + 4), I = rd32(E - 0x7F9C); if (!o) continue;
            if (!rd8(I + 0x130)) { c_stv(I + 0x120, _mm_set1_ps(rdf(rd32(E - 0x7F60)))); wk_w8(I + 0x130, 1); }
            V v; if (const int32_t kind = sc_kind(c, o); kind > 3 && kind <= 0x68) v = ldg(o + 0xD0); else { c->gpr[3] = f.b + 0xB0; c->gpr[4] = o; func_003576C8(c); drain(c); v = ldg(f.b + 0xD0); }
            const float l = jlen2(v); v = l > 1e-30f ? jmad(v, _mm_set1_ps(jrsq(l)), z) : _mm_setr_ps(1, 0, 0, 0); const V q = jmad(v, look, z); const float t = (j0(q) + j1(q)) + j2(q); if (j0(ldg(I + 0x120)) > t) continue;
            if (mine != ~0u) {
                bk_note(c, E, r); const uint32_t s = rd32(r + 8); if (!s) continue; const uint32_t id = rd32(s + 0x100); if (id == ~0u) continue;
                if (rd32(ls_call(c, func_0037DEB8, rd32(E - 0x7F5C), id) + 8) != mine) continue;
            }
        }
        if (rd32(e + 0x60) == ~0u) { wk_w32(out + 4, 0); continue; }
        const uint32_t k = rd32(out + 4); wk_w32(out + 4, k + 1); wk_w32(rd32(out) + 4 * k, i);
    }
    c->gpr[3] = (uint64_t)(int64_t)(int32_t)rd32(out + 4);
}
/* 00298A50: one job with up to eight blocks to read or write */
static void n_298A50(ppu_context* c)
{
    FxEnt e[8]; uint32_t n = 0; const uint32_t out = wa(c, 3), a = wa(c, 7), b = wa(c, 8), D = rd32(wa(c, 1) + 0x74);
    e[n++] = { 0x300, wa(c, 4), 1 }; e[n++] = { 0x280, wa(c, 5), 1 }; e[n++] = { 0x10, wa(c, 6), 1 }; e[n++] = { 0x2400, wa(c, 9), 1 }; if (b) { e[n++] = { 0x100, a, 1 }; e[n++] = { 0xC00, b, 1 }; } e[n++] = { 0x20, wa(c, 10), 2 }; e[n++] = { 0, 0, 0 };
    JFrame f(c, 0x110); fx_job(c, out, D, 6, e, n, 1); c->gpr[3] = out;
}
/* ---- 0022C1C8: the clouds of flat pictures: what is left of each, whether it is in sight, and its drawing commands ---- */
PORT_LOCAL_NS {
void rl_strip(ppu_context* c, uint32_t b, uint32_t kind, uint32_t first, uint32_t n)   /* 0041A520: draw n corners */
{
    if (!n) return; const uint32_t p = rd32(b + 8), full = n >> 8, rest = n & 255, k = full + (rest != 0); if (p + (((n + 0x9FF) >> 6) & ~3u) > rd32(b + 4) || k > 90) { c->gpr[3] = b; c->gpr[4] = kind; c->gpr[5] = first; c->gpr[6] = n; func_0041A520(c); drain(c); return; }
    uint32_t t[100]; t[0] = _byteswap_ulong(0x400C1714); t[1] = t[2] = t[3] = 0; t[4] = _byteswap_ulong(0x41808); t[5] = _byteswap_ulong(kind); t[6] = _byteswap_ulong(0x40001814 | k << 18); uint32_t at = first | 0xFF000000;
    for (uint32_t i = 0; i < full; i++, at += 256) t[7 + i] = _byteswap_ulong(at); if (rest) t[7 + full] = _byteswap_ulong((at & 0xFFFFFF) | (rest - 1) << 24); t[7 + k] = _byteswap_ulong(0x41808); t[8 + k] = 0;
    fx_put(p, t, (9 + k) * 4); wk_w32(b + 8, p + (9 + k) * 4);
}
}
static void n_22C1C8(ppu_context* c)
{
    const uint32_t W = wa(c, 3), tree = wa(c, 4) + 0x800, toc = wa(c, 2), E = rd32(toc - 0x7C7C), G = rd32(E - 0x7FFC), J = rd32(E - 0x7FCC), K = rd32(toc - 0x7C2C); JFrame f(c, 0x150); const uint32_t it = f.b + 0x74, vp = f.b + 0x70;
    vm_write32(it, W + 0x130); vm_write32(it + 4, rd32(G)); wk_w32(G, it);   /* the walk is listed, so that whoever removes an entry moves it on */
    const uint32_t kind = rd32(rd32(rd32(toc - 0x7A30) - 0x8000) + 5 * 4);
    for (;;) {
        const uint32_t x = rd32(rd32(it)); vm_write32(it, x + 0x170); if (!x) break; w_pre(rd32(x + 0x170) + 0x80);
        if (rd32(J + 0x58) && rd32(x + 0x17C)) { c->gpr[3] = J; c->gpr[4] = x + 0x178; func_002CFFE0(c); drain(c); }   /* its job must be done */
        const uint32_t some = rd16(x + 0xB4) & 0xFFFF; if (!rd8(x + 0xB7) || !rd32(x + 0xAC)) { ls_call(c, func_0022C0D8, W, x); continue; }
        if (!some || !rd32(x + 0xB0)) continue;
        const float a2 = rdf(x + 0x7C), b2 = rdf(x + 0x88); if (!rl_planes(tree, _mm_setr_ps(rdf(x + 0x74), rdf(x + 0x78), a2, a2), _mm_setr_ps(rdf(x + 0x80), rdf(x + 0x84), b2, b2))) continue;
        uint32_t at = rd32(x + 0xB0), off = 0;
        for (uint32_t j = 0; j < rd8(x + 0xB6); j++, off += 0x70) {
            const uint32_t n = rd8(rd32(x + 0xAC) + off + 0x67); if (!n) continue;
            const auto lay = [&](uint32_t v, uint32_t k, uint32_t rec, uint32_t size, uint32_t how) { c->gpr[3] = v; c->gpr[4] = k; c->gpr[5] = rec; c->gpr[6] = size; c->gpr[7] = 2; c->gpr[8] = 0; c->gpr[9] = how; n_2601F8(c); };
            vm_write32(vp, 0); lay(rd32(E - 0x7F88), 1, rd32(E - 0x7F84), 4, 2); vm_write32(vp, at); at += n * 28; lay(vp, 3, rd32(E - 0x7F80), 0x1C, 0xD);
            rl_strip(c, rd32(rd32(K - 0x7FD8)), kind, 0, n * 2); wk_2(c, rd32(rd32(E - 0x7FA0)), 0x41FC0, 0); vm_write32(vp, 0);
        }
        wk_w32(W + 0x12C, rd32(rd32(E - 0x7F8C) + 4));
    }
    uint32_t p = G, q; while ((q = rd32(p)) && q != it) p = q + 4; if (q) wk_w32(p, rd32(it + 4));   /* 004ADBA8 */
}
/* ---- 0036C810: a thick line through a tree of upright planes: which leaves it passes through, from where to where. out: records of 32 bytes {t, what is there, plane} at both ends; cb = 0 or an object that is asked about leaves and told about ends ---- */
PORT_LOCAL_NS {
struct Bs { ppu_context* c; uint32_t cb, big; float r, sx, sy, dx, dy; };
inline void bs_end(uint32_t e, float t, int32_t leaf, uint32_t plane) { c_wf(e, t); vm_write16(e + 6, (uint16_t)leaf); if (!plane) vm_write16(e + 4, 0xFFFF); else { vm_write16(e + 4, 0); vm_write32(e + 8, ~0u); vm_write32(e + 12, plane); } }
inline bool bs_ask(Bs& b, uint32_t slot, uint64_t a, uint64_t d) { b.c->gpr[4] = a; b.c->gpr[5] = d; return (uint8_t)c_vcall(b.c, b.cb, slot) != 0; }
void bs_merge(Bs& b, int32_t na, uint32_t a, int32_t nb, uint32_t d, int32_t room, int32_t& n, uint32_t out)   /* 0036C0C8: two sorted lists into the third, what touches becomes one */
{
    float ta = na > 0 ? rdf(a) : rdf(b.big), tb = nb > 0 ? rdf(d) : rdf(b.big);
    while (na | nb) {
        uint32_t x; if (ta < tb) { x = a; a += 32; ta = --na ? rdf(a) : rdf(b.big); } else { x = d; d += 32; tb = --nb ? rdf(d) : rdf(b.big); }
        if (const uint32_t l = out + n * 32 - 32; n > 0 && !(rdf(x) > rdf(l + 16))) {
            if (!(rdf(x + 16) > rdf(l + 16))) continue;
            if (!b.cb || bs_ask(b, 4, x, (uint64_t)(int64_t)(int16_t)rd16(l + 0x16))) { fx_put(l + 16, vm_base + x + 16, 16); continue; }
        }
        if (n >= room) return; fx_put(out + n++ * 32, vm_base + x, 32);
    }
}
int32_t bs_walk(Bs& b, uint32_t at, int32_t node, float t0, float t1, uint32_t in, uint32_t ex, int32_t room, uint32_t out)
{
    struct Later { float t, x, y; uint32_t ex, at; int32_t node; } st[40]; int k = 0; int32_t n = 0; JFrame f(b.c, 0xE40);
    float x0 = t0 * b.dx + b.sx, y0 = t0 * b.dy + b.sy, x1 = t1 * b.dx + b.sx, y1 = t1 * b.dy + b.sy;
    for (;;) {
        while (!(node & 0xFFFF8000)) {
            at += (uint32_t)node << 4; const float nx = rdf(at), ny = rdf(at + 4), d = rdf(at + 8), a = ((x0 * nx + 0.0f) + (y0 * ny + 0.0f)) - d, e = ((x1 * nx + 0.0f) + (y1 * ny + 0.0f)) - d;
            const int32_t back = (int16_t)rd16(at + 12), front = (int16_t)rd16(at + 14);
            if (b.r > fabsf(a) && b.r > fabsf(e)) {   /* along the plane: both sides, then one list */
                const uint32_t tmp = f.b + 0x520; const int32_t na = bs_walk(b, at, back, t0, t1, in, ex, 0x40, tmp), nb = bs_walk(b, at, front, t0, t1, in, ex, 0x40 - na, tmp + na * 32);
                bs_merge(b, na, tmp, nb, tmp + na * 32, room, n, out); node = -1; break;
            }
            if (b.r > a && b.r > e) { node = back; continue; }
            const float m = 0.0f - b.r; if (a > m && e > m) { node = front; continue; }
            const bool neg = 0.0f > a; const float t = (jrec(a - e) * a + 0.0f) * (t1 - t0) + t0; if (k < 40) st[k++] = { t1, x1, y1, ex, at, neg ? front : back };
            x1 = t * b.dx + b.sx; y1 = t * b.dy + b.sy; t1 = t; ex = at; node = neg ? back : front;
        }
        if (node != -1 && (!b.cb || bs_ask(b, 0, (uint64_t)(int64_t)node, 0))) {
            uint32_t l = out + n * 32 - 32;
            if (n <= 0 || t0 > rdf(l + 16) || (b.cb && !bs_ask(b, 4, l, (uint64_t)(int64_t)node))) {
                if (room <= n) return n;
                l = out + n++ * 32; bs_end(l, t0, node, in); if (b.cb) bs_ask(b, 8, l, (uint64_t)(int64_t)node);
            }
            bs_end(l + 16, t1, node, ex); if (b.cb) bs_ask(b, 8, l + 16, (uint64_t)(int64_t)node);
        }
        if (!k) return n;
        const Later& s = st[--k]; in = ex; ex = s.ex; at = s.at; t0 = t1; x0 = x1; y0 = y1; t1 = s.t; x1 = s.x; y1 = s.y; node = s.node;
    }
}
}
static void n_36C810(ppu_context* c)
{
    const V r = w_vr(c, 2), s = w_vr(c, 3), d = _mm_sub_ps(w_vr(c, 4), s), t0 = w_vr(c, 5), t1 = w_vr(c, 6); const auto same = [](V v) { return _mm_movemask_ps(_mm_cmpeq_ps(v, jspl(v, 0))) == 15; };
    if (!same(r) || !same(t0) || !same(t1)) { func_0036C810(c); drain(c); return; }
    const uint32_t sp = wa(c, 1); Bs b = { c, wa(c, 5), rd32(rd32(wa(c, 2) - 0x7A98) - 0x7FEC) + 0x28, j0(r), j0(s), j1(s), j0(d), j1(d) };
    c->gpr[3] = (uint64_t)(int64_t)bs_walk(b, wa(c, 3), (int32_t)wa(c, 4), j0(t0), j0(t1), rd32(sp + 0xA4), rd32(sp + 0xAC), (int32_t)rd32(sp + 0xB4), rd32(sp + 0xBC));
}
/* ---- 00362588, 00362820: a stretch of short-lived memory begins and ends: what was taken in between goes back ---- */
static void n_362588(ppu_context* c)
{
    const uint32_t H = wa(c, 3), L = rd32(rd32(wa(c, 2) - 0x7AB8) - 0x7FE4) + 8; if (!rd8(L + 0x18)) { func_00362588(c); drain(c); return; }
    JFrame f(c, 0x90); c->gpr[3] = L; c->gpr[4] = 0; func_0055D80C(c); drain(c); std::atomic_thread_fence(std::memory_order_acq_rel);
    const uint32_t n = rd32(H + 0x28); if ((int32_t)rd32(H + 0x30) < (int32_t)(n + 1)) ls_call(c, func_004D1B88, H + 0x24, n + 1);
    const uint32_t r = rd32(H + 0x24) + rd32(H + 0x28) * 8, cur = rd32(H + 0x1C); wk_w32(H + 0x28, rd32(H + 0x28) + 1); wk_w32(r, cur); wk_w32(r + 4, (int32_t)rd32(H + 0x10) > 0 ? rd32(rd32(H + 12) + cur * 12 + 8) : 0);
}
static void n_362820(ppu_context* c)
{
    const uint32_t H = wa(c, 3), L = rd32(rd32(wa(c, 2) - 0x7AB8) - 0x7FE4); JFrame f(c, 0x90);
    if (int32_t n = (int32_t)rd32(H + 0x10); n > 0) {
        const uint32_t top = rd32(H + 0x24) + rd32(H + 0x28) * 8 - 8, P = rd32(H + 12); uint32_t t = rd32(top), x = P + rd32(H + 0x1C) * 12; const uint32_t to = P + t * 12;
        for (; x > to; x -= 12) wk_w32(x + 8, rd32(x));
        uint32_t fr = rd32(top + 4); wk_w32(H + 0x1C, t); if (!fr) fr = rd32(x); wk_w32(x + 8, fr);
        while ((int32_t)(t + 1) < n) {
            wk_w32(H + 0x10, --n); const uint32_t p = rd32(rd32(H + 12) + n * 12); if (p && !(p >= rd32(L) && p < rd32(L + 4))) ls_call(c, func_00361FD8, p);
            t = rd32(H + 0x1C); n = (int32_t)rd32(H + 0x10);
        }
    }
    wk_w32(H + 0x28, rd32(H + 0x28) - 1); c->gpr[3] = L + 8; func_0055D82C(c); drain(c); std::atomic_thread_fence(std::memory_order_acq_rel);
}
/* ---- 00251490: the shadow jobs of a view: one for every group of things that casts any ---- */
static void n_251490(ppu_context* c)
{
    const uint32_t A = wa(c, 3), W = wa(c, 4), off = wa(c, 5) * 28, E = rd32(wa(c, 2) - 0x7C38), D = rd32(W + 0x8A0), L = W + 0x8A4; if (!D) { func_00251490(c); drain(c); return; }
    JFrame f(c, 0x7FD0); const uint32_t G = rd32(E - 0x7FF0), cam = rd32(W + 0x2E0), no = rd32(G + 0x140) + 1, vn = rd32(W + 0x820), vb = rd32(W + 0x81C); wk_w32(G + 0x140, no); wk_w32(W + 0x8B8, no);
    const auto be = [](uint32_t v) { return _byteswap_ulong(v); }; const auto bf = [](float x) { uint32_t u; memcpy(&u, &x, 4); return _byteswap_ulong(u); };
    alignas(16) uint32_t R[32]; const uint32_t tab = rd32(E - 0x7FC0); const float k = rdf(cam + 0x2A8); memcpy(R + 4, vm_base + ((cam + 0x9B0) & ~15u), 16); memcpy(R + 8, vm_base + (rd32(E - 0x7FC4) & ~15u), 16);
    R[12] = be(vn); R[14] = be(rd32(W + 0x284)); R[15] = be(W); R[16] = be(no); R[17] = be(A + 0x100); R[18] = be(rd32(A + 0x108)); R[19] = be(A + 0x180); R[20] = be(rd32(A + 0x188)); for (uint32_t i = 0; i < 7; i++) R[22 + i] = bf(rdf(tab + 4 + 4 * i) * k); R[29] = bf(rdf(rd32(E - 0x7FBC)));
    uint32_t all = 0; for (uint32_t o = rd32(A); o; o = rd32(o + 0x98)) all += rd32(o + off + 0x18) != 0;
    if ((int32_t)rd32(L + 4) < 0) ls_call(c, func_004B5BA8, L, 0); else wk_w32(L + 4, 0); if ((int32_t)rd32(L + 12) < (int32_t)all) ls_call(c, func_004B5A08, L, all);
    for (uint32_t o = rd32(A); o; o = rd32(o + 0x98)) {
        const uint32_t e = o + off, size = rd32(e + 0x18); if (!size) continue;
        const uint32_t n = rd32(L + 4); if ((int32_t)rd32(L + 12) < (int32_t)(n + 1)) ls_call(c, func_004B5B30, L, n + 1);
        const uint32_t r = rd32(L) + n * 128; wk_w32(L + 4, n + 1); R[13] = be(size); R[21] = be(0x00200000u | (o == A + 12 ? 0x100u : 0) | rd8(r + 0x57)); fx_put(r + 16, R + 4, 0x68);
        const FxEnt J[5] = { { 0x70, r + 16, 1 }, { vn << 5, vb, 1 }, { (size + 15) & ~15u, rd32(e + 0x14), 1 }, { 0x5800, 0, 2 }, { 0x7000, 0, 0 } };
        JFrame g(c, 0x110); const uint32_t out = g.b + 0x70; fx_job(c, out, D, 2, J, 5, 0); fx_put(r, vm_base + out, 12);
    }
}
/* ---- 00321FA0: a joint chain's part in the pose follows its goal; 00019BB0: how much time it gets ---- */
PORT_LOCAL_NS {
inline float ph_step(uint32_t o, uint32_t toc) { const uint32_t q = rd32(rd32(rd32(o + 0x1C) + 0x160) + 0x610), t = rd32(rd32(toc - 0x7FA0) - 0x7FE8); return rdf(t + (q && rd8(q + 0x1C) ? 0x28 : 8)); }
void ph_part(ppu_context* c, uint32_t o, float v)   /* 0001B358, how = 0 */
{
    if (rd8(o + 0x5A) == 1) return; const uint32_t p = rd32(o + 0x8C); if (!p) return;
    if (rdf(p + 0x30) != 0.0f) { c->gpr[3] = o; c->fpr[1] = 0.0; func_0001B2A0(c); drain(c); }
    const float cap = rdf(p + 0x2C); float w = 0.0f; if (!(v < 0.0f)) w = v - cap >= 0.0f ? cap : v;
    if (rdf(p + 0x28) == w) return; c_wf(p + 0x28, w); const uint32_t q = rd32(rd32(o + 0x1C) + 0x160); ls_call(c, func_00023C18, q, p); ls_call(c, func_00023BA8, q);
}
}
static void n_019BB0(ppu_context* c) { c->fpr[1] = ph_step(wa(c, 3), wa(c, 2)); }
static void n_321FA0(ppu_context* c)
{
    const uint32_t o = wa(c, 3), p = rd32(o + 0x8C), toc = wa(c, 2); constexpr float least = rl_f(0x3A83126F); const float dt = ph_step(o, toc); if (!(dt > least)) return; const float most = p ? rdf(p + 0x2C) : 0.0f; if (!(most > least)) return;
    JFrame f(c, 0x130); const uint32_t T = rd32(rd32(toc - 0x7B4C) - 0x7FD4), rng = (o + 0x150) & ~15u; float a = rdf(rng), w = rdf(rng + 4) - a;
    stvr(c, 2, _mm_setr_ps(jrec(most) * (w * rdf(o + 0x90) + 0.0f) + 0.0f, 0.0f, 0.25f, 0.25f)); c->fpr[1] = rdf(o + 0x160); c->fpr[2] = rdf(o + 0x164); c->fpr[3] = dt; c->gpr[9] = 0; n_388738(c); const float x = (float)c->fpr[1]; c_wf(o + 0x160, x);
    a = rdf(rng); w = rdf(rng + 4) - a; const float t = w_gt(ldg(T + 0x80), _mm_set1_ps(w), 15) ? rdf(T + (a >= x ? 0x100 : 0x110)) : jrec(w) * (x - a) + 0.0f; ph_part(c, o, most * t + 0.0f);
}
/* 0037A1B0: does the line from v2 to v3 touch the box at r3 */
static void n_37A1B0(ppu_context* c)
{
    const uint32_t B = wa(c, 3) & ~15u; const V a = w_vr(c, 2), b = w_vr(c, 3), lo = ldg(B), hi = ldg(B + 16), z = _mm_setzero_ps(), one = _mm_set1_ps(1.0f); c->gpr[3] = 0;
    if (!w_gt(hi, w_min(a, b), 15) || !w_gt(w_max(a, b), lo, 15)) return;
    const V d = _mm_sub_ps(b, a), r = _mm_div_ps(one, d), q = jmad(_mm_sub_ps(one, _mm_mul_ps(r, d)), r, r), h = jmad(q, _mm_sub_ps(hi, a), z), l = jmad(q, _mm_sub_ps(lo, a), z);
    const V use = _mm_cmpgt_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f), d), _mm_set1_ps(rl_f(0x38D1B717))); V in = _mm_blendv_ps(z, w_min(l, h), use), out = _mm_blendv_ps(one, w_max(l, h), use);
    in = w_max(w_max(in, _mm_shuffle_ps(in, in, 0xB1)), z); in = w_max(in, _mm_shuffle_ps(in, in, 0x4E)); out = w_min(w_min(out, _mm_shuffle_ps(out, out, 0xB1)), one); out = w_min(out, _mm_shuffle_ps(out, out, 0x4E)); c->gpr[3] = _mm_comigt_ss(out, in);
}
/* not written yet */
