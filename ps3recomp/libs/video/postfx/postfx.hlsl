/* postfx.hlsl -- the optional picture steps of rsx_postfx.h: FXAA, SMAA, ambient occlusion. Written for this port after the published
 * descriptions (Lottes 2009; Jimenez et al. 2012; Jimenez et al. 2016, "Practical Realtime Strategies for Accurate Indirect Occlusion");
 * no code or tables of others. tools/make_postfx.py compiles every entry point into postfx_cso.h. */
cbuffer C : register(b0) {
    float4 cam0, cam1, cam2, cam3;   /* camera-relative world -> clip, by rows (D3D depth) */
    float4 inv0, inv1, inv2, inv3;   /* the other way */
    float4 sz;                       /* picture width, height, 1 / width, 1 / height */
    float4 p0, p1;                   /* per step, see there */
};
SamplerState lin : register(s0);
SamplerState pnt : register(s1);
Texture2D<float4> t0 : register(t0);
Texture2D<float4> t1 : register(t1);
Texture2D<float4> t2 : register(t2);
RWTexture2D<float4> u0 : register(u0);

float luma(float3 c) { return dot(c, float3(0.299, 0.587, 0.114)); }

/* ------------------------------------------------------------------ FXAA
 * t0 = the picture, u0 = the result. An edge is followed in both directions until the brightness across it changes; the nearer end
 * says how far the pixel's sample moves over the edge. p0.x: smallest contrast, p0.y: smallest share of the brightest neighbour,
 * p0.z: how much single pixels are softened */
float fl(float2 uv) { return luma(t0.SampleLevel(lin, uv, 0).rgb); }
[numthreads(8, 8, 1)] void cs_fxaa(uint2 id : SV_DispatchThreadID)
{
    if (any(id >= uint2(sz.xy))) return;
    const float2 px = sz.zw, uv = (id + 0.5) * px;
    const float4 mid = t0.Load(int3(id, 0));
    const float m = luma(mid.rgb), n = fl(uv + float2(0, -px.y)), s = fl(uv + float2(0, px.y)), w = fl(uv + float2(-px.x, 0)), e = fl(uv + float2(px.x, 0));
    const float lo = min(m, min(min(n, s), min(w, e))), hi = max(m, max(max(n, s), max(w, e))), range = hi - lo;
    if (range < max(p0.x, hi * p0.y)) { u0[id] = mid; return; }
    const float nw = fl(uv - px), se = fl(uv + px), ne = fl(uv + float2(px.x, -px.y)), sw = fl(uv + float2(-px.x, px.y));
    /* along the rows or along the columns? */
    const float eh = abs(nw + sw - 2 * w) + 2 * abs(n + s - 2 * m) + abs(ne + se - 2 * e);
    const float ev = abs(nw + ne - 2 * n) + 2 * abs(w + e - 2 * m) + abs(sw + se - 2 * s);
    const bool hz = eh >= ev;
    const float a = hz ? n : w, b = hz ? s : e, ga = abs(a - m), gb = abs(b - m);
    const float st = (ga >= gb ? -1.0 : 1.0) * (hz ? px.y : px.x);          /* towards the other side of the edge */
    const float g = max(ga, gb) * 0.25, avg = 0.5 * ((ga >= gb ? a : b) + m);
    const float2 across = hz ? float2(0, st) : float2(st, 0), along = hz ? float2(px.x, 0) : float2(0, px.y);
    const float2 base = uv + across * 0.5;
    static const float step[12] = { 1, 1, 1, 1, 1, 1.5, 2, 2, 2, 2, 4, 8 };
    float2 q0 = base, q1 = base; float d0 = 0, d1 = 0; bool e0 = false, e1 = false; float dist0 = 0, dist1 = 0;
    [loop] for (int i = 0; i < 12 && !(e0 && e1); i++) {
        if (!e0) { dist0 += step[i]; d0 = fl(base - along * dist0) - avg; e0 = abs(d0) >= g; }
        if (!e1) { dist1 += step[i]; d1 = fl(base + along * dist1) - avg; e1 = abs(d1) >= g; }
    }
    const bool first = dist0 < dist1; const float near_ = min(dist0, dist1), len = dist0 + dist1;
    const bool right = ((first ? d0 : d1) < 0) != (m - avg < 0);              /* the nearer end is the one this pixel belongs to */
    const float oe = right ? 0.5 - near_ / len : 0.0;
    const float sub = saturate(abs((2 * (n + s + w + e) + nw + ne + sw + se) / 12 - m) / range), ss = sub * sub * (3 - 2 * sub), os = ss * ss * p0.z;
    u0[id] = float4(t0.SampleLevel(lin, uv + across * max(oe, os), 0).rgb, mid.a);
}

/* ------------------------------------------------------------------ SMAA
 * 1. cs_smaa_edges: t0 = the picture, u0 = edges: x = between this pixel and its left neighbour, y = its upper one. p0.x: smallest contrast */
float dif(float3 a, float3 b) { const float3 d = abs(a - b); return max(d.x, max(d.y, d.z)); }
float3 pix(int2 p) { return t0.Load(int3(clamp(p, 0, int2(sz.xy) - 1), 0)).rgb; }
[numthreads(8, 8, 1)] void cs_smaa_edges(uint2 id : SV_DispatchThreadID)
{
    const int2 p = id; if (any(id >= uint2(sz.xy))) return;
    const float3 c = pix(p); const float l = dif(c, pix(p + int2(-1, 0))), t = dif(c, pix(p + int2(0, -1)));
    float2 e = step(p0.x, float2(l, t));
    if (e.x + e.y == 0) { u0[id] = 0; return; }
    /* an edge beside one of twice the contrast does not show */
    const float3 cl = pix(p + int2(-1, 0)), ct = pix(p + int2(0, -1));
    const float r = dif(c, pix(p + int2(1, 0))), b = dif(c, pix(p + int2(0, 1))), ll = dif(cl, pix(p + int2(-2, 0))), tt = dif(ct, pix(p + int2(0, -2)));
    const float m = max(max(max(l, t), max(r, b)), max(ll, tt));
    u0[id] = float4(e * step(0.5 * m, float2(l, t)), 0, 0);
}
/* 2. cs_smaa_weights: t0 = edges, u0 = how much of the neighbour comes in: x = the pixel above takes from this one, y = this one from
 * above, z = the left one from this one, w = this one from the left. p0.x: how far an edge is followed */
float2 edg(int2 p) { return t0.Load(int3(p, 0)).xy; }
float run(float yl, float yr, float d, float x0, float x1, bool up)   /* the new edge over [x0, x1] of its d pixels: the area on one side of the old one */
{
    /* ends on different sides: a straight line; otherwise two that meet in the middle */
    float ya, yb;
    if (yl * yr < 0) { ya = lerp(yl, yr, x0 / d); yb = lerp(yl, yr, x1 / d); }
    else { const float h = 0.5 * d;
        ya = x0 <= h ? yl * (1 - x0 / h) : yr * (x0 / h - 1); yb = x1 <= h ? yl * (1 - x1 / h) : yr * (x1 / h - 1);
        if (x0 < h && x1 > h) {   /* the middle of this pixel is the bend: two triangles */
            const float s0 = 0.5 * (h - x0) * ya, s1 = 0.5 * (x1 - h) * yb; return up ? max(s0, 0) + max(s1, 0) : max(-s0, 0) + max(-s1, 0); } }
    if (!up) { ya = -ya; yb = -yb; }
    if (ya <= 0 && yb <= 0) return 0;
    if (ya >= 0 && yb >= 0) return 0.5 * (ya + yb) * (x1 - x0);
    const float t = ya / (ya - yb); return ya > 0 ? 0.5 * ya * t * (x1 - x0) : 0.5 * yb * (1 - t) * (x1 - x0);
}
/* dir = along the edge, o = across it (to the pixel on the other side); k = which component holds the edge itself, its crossings are in the other */
float2 follow(int2 p, int2 dir, int2 o, bool top)
{
    const int far = (int)p0.x; int l = 0, r = 0; bool2 cl, cr;
    /* back: the run ends where the edge does, or where another one crosses it */
    [loop] for (;;) { const int2 q = p - dir * l; const float2 a = edg(q), b = edg(q + o); cl = top ? bool2(b.x > 0, a.x > 0) : bool2(b.y > 0, a.y > 0);
        if (any(cl) || l >= far) break; const float2 nx = edg(q - dir); if ((top ? nx.y : nx.x) == 0) break; l++; }
    [loop] for (;;) { const int2 q = p + dir * (r + 1); const float2 a = edg(q), b = edg(q + o); cr = top ? bool2(b.x > 0, a.x > 0) : bool2(b.y > 0, a.y > 0);
        if (any(cr) || r >= far) break; if ((top ? a.y : a.x) == 0) break; r++; }
    const float yl = cl.x == cl.y ? 0.0 : cl.x ? 0.5 : -0.5, yr = cr.x == cr.y ? 0.0 : cr.x ? 0.5 : -0.5;
    if (yl == 0 && yr == 0) return 0;
    const float d = l + r + 1;
    float2 a = float2(run(yl, yr, d, l, l + 1, true), run(yl, yr, d, l, l + 1, false));
    if (yl * yr > 0) a *= saturate(sqrt(d / 8.0) * 0.9 + 0.1);   /* short bumps are mostly real shapes (corners, letters) */
    return a;
}
[numthreads(8, 8, 1)] void cs_smaa_weights(uint2 id : SV_DispatchThreadID)
{
    if (any(id >= uint2(sz.xy))) return;
    const float2 e = edg(id); float4 w = 0;
    if (e.y > 0) w.xy = follow(id, int2(1, 0), int2(0, -1), true);
    if (e.x > 0) w.zw = follow(id, int2(0, 1), int2(-1, 0), false);
    u0[id] = w;
}
/* 3. cs_smaa_blend: t0 = the picture, t1 = weights, u0 = the result */
[numthreads(8, 8, 1)] void cs_smaa_blend(uint2 id : SV_DispatchThreadID)
{
    if (any(id >= uint2(sz.xy))) return;
    const int2 p = id; const float4 c = t0.Load(int3(p, 0)), w = t1.Load(int3(p, 0));
    const float up = w.y, left = w.w, down = t1.Load(int3(p + int2(0, 1), 0)).x, right = t1.Load(int3(p + int2(1, 0), 0)).z;
    if (up + left + down + right < 1e-5) { u0[id] = c; return; }
    float3 r = c.rgb;
    if (max(up, down) >= max(left, right)) r += (pix(p + int2(0, -1)) - c.rgb) * up + (pix(p + int2(0, 1)) - c.rgb) * down;
    else r += (pix(p + int2(-1, 0)) - c.rgb) * left + (pix(p + int2(1, 0)) - c.rgb) * right;
    u0[id] = float4(r, c.a);
}

/* ------------------------------------------------------------------ ambient occlusion
 * 1. cs_ao: t0 = the scene's depth, t1 = its normals (world), u0 = half the size: x = how much of the surroundings a point sees, y = its distance.
 * p0: radius (cm), strength (power), the largest radius in pixels of the half picture, 1 / (half size's height scale); p1.xy = half size,
 * p1.z: the light that is left in the deepest corner, p1.w: how much a gap behind a thin thing (grass, wire) lets through */
float3 pos(float2 uv, float z) { const float4 c = float4(uv.x * 2 - 1, 1 - uv.y * 2, z, 1); return float3(dot(inv0, c), dot(inv1, c), dot(inv2, c)) / dot(inv3, c); }
float dist(float2 uv, float z) { return 1.0 / dot(inv3, float4(uv.x * 2 - 1, 1 - uv.y * 2, z, 1)); }
static const float2 bay[16] = { { 0, 0 }, { 8, 5 }, { 2, 10 }, { 10, 15 }, { 12, 7 }, { 4, 2 }, { 14, 13 }, { 6, 8 }, { 3, 11 }, { 11, 14 }, { 1, 1 }, { 9, 4 }, { 15, 12 }, { 7, 9 }, { 13, 6 }, { 5, 3 } };
#define SLICES 2
#define STEPS 5
[numthreads(8, 8, 1)] void cs_ao(uint2 id : SV_DispatchThreadID)
{
    if (any(id >= uint2(p1.xy))) return;
    const int2 f = id * 2; const float2 uv = (f + 0.5) * sz.zw; const float z = t0.Load(int3(f, 0)).x;
    if (z >= 1.0) { u0[id] = float4(1, 1e6, 0, 0); return; }
    const float3 P = pos(uv, z); const float w = dist(uv, z);
    float3 N = t1.Load(int3(f, 0)).xyz * 2 - 1; const float nl = dot(N, N);
    const float3 V = -normalize(P);
    float rpx = p0.x / (w * p0.w);                                       /* the radius in pixels of the half picture */
    const float show = saturate((rpx - 1.5) / 2.5);                      /* too small to see: fades out with the distance */
    if (show <= 0 || nl < 0.05) { u0[id] = float4(1, w, 0, 0); return; }
    N *= rsqrt(nl); rpx = min(rpx, p0.z);
    const float R = rpx * w * p0.w, ir2 = 1.0 / (R * R);
    const float2 no = (bay[(id.x & 3) + (id.y & 3) * 4] + 0.5) / 16;
    /* the picture's axes in the world: what moves a point to the right / down */
    const float3 X = normalize(cam0.xyz - cam3.xyz * dot(cam0.xyz, cam3.xyz) / dot(cam3.xyz, cam3.xyz)), Y = -normalize(cam1.xyz - cam3.xyz * dot(cam1.xyz, cam3.xyz) / dot(cam3.xyz, cam3.xyz));
    float vis = 0;
    for (int s = 0; s < SLICES; s++) {
        const float phi = (s + no.x) * (3.14159265 / SLICES); float2 dir; sincos(phi, dir.y, dir.x);
        const float3 D = X * dir.x + Y * dir.y, T = D - V * dot(D, V), A = normalize(cross(T, V)), PN = N - A * dot(N, A);
        const float pl = length(PN) + 1e-6, cn = saturate(dot(PN, V) / pl), n = (dot(T, PN) >= 0 ? 1.0 : -1.0) * acos(cn), sn = sin(n);
        for (int side = 0; side < 2; side++) {
            const float sg = side ? -1.0 : 1.0, low = cos(n + sg * 1.5707963); float ch = low;
            [loop] for (int i = 0; i < STEPS; i++) {
                /* read between the pixels: the stored depth is even over a flat surface, so a sample stays in the plane it is measured in
                 * (moved to whole pixels, ground seen at a shallow angle covered itself) */
                const float t = (i + no.y) / STEPS; const float2 q = uv + dir * (sg * 2.0 * (1.0 + t * t * rpx)) * sz.zw;
                if (any(q < 0) || any(q > 1)) break;
                const float3 d = pos(q, t0.SampleLevel(lin, q, 0).x) - P;
                const float d2 = dot(d, d) + 1e-4, c = dot(d, V) * rsqrt(d2);
                const float e = lerp(low, c, saturate(1.15 - d2 * ir2)); ch = e > ch ? e : lerp(ch, e, p1.w);
            }
            const float h = sg * acos(clamp(ch, -1, 1));
            vis += pl * 0.25 * (cn + 2 * h * sn - cos(2 * h - n));
        }
    }
    vis = lerp(p1.z, 1, pow(saturate(vis / SLICES), p0.y));
    u0[id] = float4(lerp(1, vis, show), w, 0, 0);
}
/* 2. cs_ao_blur: t0 = cs_ao's picture, u0 = the same smoothed: 4 x 4 pixels hold every direction and step of the pattern once */
[numthreads(8, 8, 1)] void cs_ao_blur(uint2 id : SV_DispatchThreadID)
{
    if (any(id >= uint2(p1.xy))) return;
    const int2 p = id, mx = int2(p1.xy) - 1; const float2 c = t0.Load(int3(p, 0)).xy;
    /* a slanted surface changes its distance evenly: that slope is no edge */
    const float l = t0.Load(int3(max(p - int2(1, 0), 0), 0)).y, r = t0.Load(int3(min(p + int2(1, 0), mx), 0)).y, t = t0.Load(int3(max(p - int2(0, 1), 0), 0)).y, b = t0.Load(int3(min(p + int2(0, 1), mx), 0)).y;
    const float2 sl = float2(abs(r - c.y) < abs(c.y - l) ? r - c.y : c.y - l, abs(b - c.y) < abs(c.y - t) ? b - c.y : c.y - t);
    const float k = 1.0 / (0.02 * c.y); float a = 0, ws = 0;
    for (int y = -2; y < 3; y++) for (int x = -2; x < 3; x++) {
        const float2 s = t0.Load(int3(clamp(p + int2(x, y), 0, mx), 0)).xy;
        const float g = (abs(x) == 2 ? 0.5 : 1.0) * (abs(y) == 2 ? 0.5 : 1.0);   /* five pixels with half the outer ones = four */
        const float e = g * saturate(1.0 - abs(s.y - c.y - dot(sl, float2(x, y))) * k); a += s.x * e; ws += e;
    }
    u0[id] = float4(ws > 1e-3 ? a / ws : c.x, c.y, 0, 0);
}
/* 3. at full size: t0 = depth, t1 = the smoothed half picture. The four nearest points that lie at the same distance */
float ao_up(int2 p)
{
    const float2 uv = (p + 0.5) * sz.zw; const float z = t0.Load(int3(p, 0)).x; if (z >= 1.0) return 1.0;
    const float w = dist(uv, z), k = 1.0 / (0.03 * w); const float2 h = p * 0.5; const int2 b = int2(floor(h)), mx = int2(p1.xy) - 1; const float2 f = h - b;
    float a = 0, ws = 0, best = 1e9, near_ = 1;
    for (int i = 0; i < 4; i++) {
        const int2 o = int2(i & 1, i >> 1); const float2 s = t1.Load(int3(min(b + o, mx), 0)).xy; const float dd = abs(s.y - w);
        const float g = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y) * saturate(1.0 - dd * k); a += s.x * g; ws += g;
        if (dd < best) { best = dd; near_ = s.x; }
    }
    return ws > 0.02 ? a / ws : near_;
}
struct V { float4 p : SV_Position; };
V vs_full(uint id : SV_VertexID) { V o; o.p = float4(float2((id << 1) & 2, id & 2) * float2(2, -2) + float2(-1, 1), 0, 1); return o; }
/* into the alpha of the normals with the blend "s + s * old": the light shaders' 0.5 * old + 0.5, times the occlusion. p0.x = 0: without it */
float4 ps_ao(V i) : SV_Target { return 0.5 * (p0.x > 0 ? ao_up(int2(i.p.xy)) : 1.0); }
/* tests: the same as a picture */
[numthreads(8, 8, 1)] void cs_ao_show(uint2 id : SV_DispatchThreadID) { if (all(id < uint2(sz.xy))) u0[id] = float4(ao_up(id).xxx, 1); }
