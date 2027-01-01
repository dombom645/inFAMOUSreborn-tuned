/* relay 15: which way the camera moved, worked out from the frame's objects (included by rsx_dlss.cpp, before cam_note).
 *
 * Every followed object of this frame is looked up in the last frame's list and the shift most of them agree on wins. That ran
 * on the command walker after every frame with two tables of 256 KB each and up to 64 x 1000 distance tests one by one
 * (0.10-0.18 ms a frame). Same result now with 32 KB tables that stay in the first cache and eight distance tests at a time.
 * Test: _bench/_t/relay15/camtest.cpp, against the old code. */
#pragma once
#include <math.h>
/* relay 20: the frame's camera matrices, each with how many draws used it.
 *
 * Both the recording threads and the join looked for a matrix by comparing it with every one seen so far. Characters keep bones in
 * the same registers, so a busy frame has hundreds of different ones: 0.5 ms a frame on the command walker at the tower and as much
 * in its helpers. Now a table by hash. Same list in the same order (first seen first), so the same matrix wins.
 * Test: _bench/_t/r20/camset.cpp, against the old code. */
#include <vector>
struct CamVote { uint64_t h; uint32_t n; float zs, zo; float raw[16]; };   /* raw = c263..c266 as they were */
static __forceinline uint64_t cam_hash(const float* m)
{
    uint64_t a[8]; memcpy(a, m, 64); uint64_t h0, h1, h2, h3;
    const uint64_t l0 = _umul128(a[0] ^ 0xA0761D6478BD642Full, a[1] ^ 0xE7037ED1A0B428DBull, &h0), l1 = _umul128(a[2] ^ 0x8EBC6AF09C88C6E3ull, a[3] ^ 0x589965CC75374CC3ull, &h1);
    const uint64_t l2 = _umul128(a[4] ^ 0x1D8E4E27C47D124Full, a[5] ^ 0xEB44ACCAB455D165ull, &h2), l3 = _umul128(a[6] ^ 0x9E3779B97F4A7C15ull, a[7] ^ 0xD6E8FEB86659FD93ull, &h3);
    const uint64_t x = l0 ^ h0 ^ _rotl64(l1 ^ h1, 17), y = l2 ^ h2 ^ _rotl64(l3 ^ h3, 31); uint64_t h; const uint64_t l = _umul128(x ^ 0x2D358DCCAA6C78A5ull, y ^ 0x8BB84B93962EACC9ull, &h);
    return l ^ h;
}
struct CamSet {
    std::vector<CamVote> v; std::vector<uint32_t> tab; uint32_t gen = 0; size_t last = 0;   /* tab: round << 20 | place in v + 1 */
    static const uint32_t IDX = (1u << 20) - 1u;
    void grow()
    {
        const size_t n = tab.empty() ? 1024 : tab.size() * 2; tab.assign(n, 0u); gen = 1u;
        for (size_t k = 0; k < v.size(); k++) { size_t i = (size_t)v[k].h & (n - 1); while (tab[i]) i = (i + 1) & (n - 1); tab[i] = gen << 20 | (uint32_t)(k + 1); }
    }
    /* the matrix's place, added with no votes when it is new */
    size_t at(uint64_t h, const float* m, float zs, float zo)
    {
        if ((v.size() + 1) * 2 > tab.size()) grow();
        const size_t mask = tab.size() - 1; size_t i = (size_t)h & mask;
        for (; tab[i] >> 20 == gen; i = (i + 1) & mask) { const size_t k = (tab[i] & IDX) - 1u; if (v[k].h == h && !memcmp(v[k].raw, m, 64)) return k; }
        if (v.size() >= IDX - 1u) return v.size() - 1;      /* a million matrices: cannot happen */
        CamVote c; c.h = h; c.n = 0; c.zs = zs; c.zo = zo; memcpy(c.raw, m, 64); v.push_back(c); tab[i] = gen << 20 | (uint32_t)v.size();
        return v.size() - 1;
    }
    __forceinline void note(const float* m, float zs, float zo)
    {
        if (last < v.size()) {                              /* nearly always the draw before's camera */
            const float* const r = v[last].raw;
            const __m256i d = _mm256_or_si256(_mm256_xor_si256(_mm256_loadu_si256((const __m256i*)r), _mm256_loadu_si256((const __m256i*)m)),
                                              _mm256_xor_si256(_mm256_loadu_si256((const __m256i*)(r + 8)), _mm256_loadu_si256((const __m256i*)(m + 8))));
            if (_mm256_testz_si256(d, d)) { v[last].n++; return; }
        }
        last = at(cam_hash(m), m, zs, zo); v[last].n++;
    }
    void join(const CamSet& o) { for (const CamVote& c : o.v) v[at(c.h, c.raw, c.zs, c.zo)].n += c.n; }
    void clear() { v.clear(); last = 0; if (++gen >> 12) { gen = 1u; memset(tab.data(), 0, tab.size() * 4); } }
};
struct ObjT { uint64_t h; float t[3]; uint32_t n; };
struct ObjTab {   /* one frame's objects by hash */
    static const uint32_t N = 1u << 14, CAP = N / 2;   /* ~1500 objects are followed (s_obj_skip); more than CAP only in the first frames */
    alignas(64) uint16_t idx[N] = {};                  /* place in the list + 1 */
    ObjT list[CAP]; uint32_t n = 0;
    __forceinline uint32_t slot(uint64_t h) const
    {
        uint32_t i = (uint32_t)((h ^ (h >> 29)) & (N - 1));
        while (idx[i] && list[idx[i] - 1].h != h) i = (i + 1) & (N - 1);
        return i;
    }
    void add(const ObjT& o)
    {
        const uint32_t i = slot(o.h);
        if (idx[i]) { list[idx[i] - 1].n += o.n; return; }
        if (n >= CAP) return;
        list[n++] = o; idx[i] = (uint16_t)n;
    }
    void clear() { memset(idx, 0, sizeof idx); n = 0; }
};
struct CamMove { float d[3]; int ok; size_t agree, of; };   /* of = 0: too few objects to tell */

/* objects of `cur` within 0.5 cm of the shift c, among n of them */
static __forceinline __m256 cam_near(const float* x, const float* y, const float* z, const __m256* c, __m256 half, __m256 sign)
{
    const __m256 a = _mm256_andnot_ps(sign, _mm256_sub_ps(_mm256_loadu_ps(x), c[0]));
    const __m256 b = _mm256_andnot_ps(sign, _mm256_sub_ps(_mm256_loadu_ps(y), c[1]));
    const __m256 e = _mm256_andnot_ps(sign, _mm256_sub_ps(_mm256_loadu_ps(z), c[2]));
    return _mm256_and_ps(_mm256_and_ps(_mm256_cmp_ps(a, half, _CMP_LT_OQ), _mm256_cmp_ps(b, half, _CMP_LT_OQ)), _mm256_cmp_ps(e, half, _CMP_LT_OQ));
}
static CamMove cam_move(const ObjTab& cur, const ObjTab& prev)
{
    static float d[3][ObjTab::CAP + 8], s[3][1024 + 8];
    CamMove r = {{0, 0, 0}, 0, 0, 0}; size_t n = 0;
    for (uint32_t k = 0; k < cur.n; k++) {
        const ObjT& o = cur.list[k];
        if (o.n != 1) continue;                            /* instanced copies are ambiguous */
        const uint32_t i = prev.idx[prev.slot(o.h)]; if (!i) continue;
        const ObjT& q = prev.list[i - 1]; if (q.n != 1) continue;
        d[0][n] = q.t[0] - o.t[0]; d[1][n] = q.t[1] - o.t[1]; d[2][n] = q.t[2] - o.t[2]; n++;
    }
    if (n < 8) return r;
    /* 64 candidates against at most ~1000 objects: the winner must hold a third of them, so a sample finds it */
    const size_t ci = n / 64 + 1, cv = n / 1000 + 1; size_t nv = 0;
    for (size_t j = 0; j < n; j += cv, nv++) { s[0][nv] = d[0][j]; s[1][nv] = d[1][j]; s[2][nv] = d[2][j]; }
    for (size_t k = nv; k < ((nv + 7) & ~(size_t)7); k++) s[0][k] = s[1][k] = s[2][k] = NAN;   /* never near */
    const __m256 half = _mm256_set1_ps(0.5f), sign = _mm256_set1_ps(-0.0f); size_t bi = 0, bn = 0;
    for (size_t i = 0; i < n; i += ci) {
        const __m256 c[3] = { _mm256_set1_ps(d[0][i]), _mm256_set1_ps(d[1][i]), _mm256_set1_ps(d[2][i]) }; size_t m = 0;
        for (size_t j = 0; j < nv; j += 8) m += (size_t)__builtin_popcount((unsigned)_mm256_movemask_ps(cam_near(s[0] + j, s[1] + j, s[2] + j, c, half, sign)));
        if (m > bn) { bn = m; bi = i; }
        if (bn * 2 > nv) break;                            /* more than half: no other can have more */
    }
    r.agree = bn; r.of = nv;
    if (bn < 6 || bn * 3 < nv) return r;
    for (size_t k = n; k < ((n + 7) & ~(size_t)7); k++) d[0][k] = d[1][k] = d[2][k] = NAN;
    const __m256 c[3] = { _mm256_set1_ps(d[0][bi]), _mm256_set1_ps(d[1][bi]), _mm256_set1_ps(d[2][bi]) };
    double sum[3] = {0, 0, 0}; size_t m = 0;
    for (size_t j = 0; j < n; j += 8)
        for (unsigned b = (unsigned)_mm256_movemask_ps(cam_near(d[0] + j, d[1] + j, d[2] + j, c, half, sign)); b; b &= b - 1u) {
            const size_t e = j + (size_t)__builtin_ctz(b); sum[0] += d[0][e]; sum[1] += d[1][e]; sum[2] += d[2][e]; m++; }
    for (int k = 0; k < 3; k++) r.d[k] = (float)(sum[k] / (double)m);
    r.ok = 1; return r;
}
