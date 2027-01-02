/* rsx_postfx.h (part of rsx_d3d12_backend.c) -- picture steps the game does not have, all off by default (Settings > Video / Graphics).
 *
 *   POST_AA=off|fxaa|smaa   smooth edges without an upscaler or before FSR 1.0 (DLSS, DLAA and the newer FSR do it themselves): right after the
 *                           draw that puts the finished scene on the display buffer, so the HUD stays as it is
 *   AMBIENT_OCC=0|1|2       corners and the places where things stand close together get less of the indirect light. Worked out from the scene's
 *                           depth and normals before the first light that uses it (rsx_postfx_patch.h: how the light programs get it); sun and
 *                           lamps are not changed. PFX_AO=<file>: other values (test)
 *   FX_RES=0|1              smoke, fire and glow at the size the scene is rendered at instead of the game's 512x288 (particle_size)
 *
 * The switch is made in gfxset_tick (pfx_apply: both threads and the GPU idle); everything a frame needs is there before the first one uses it.
 * In the frame: pfx_plan before the replay, pfx_at from rs_step at the noted draws, pfx_end behind the last one. */
#include "postfx/postfx_cso.h"
#define PFX_DESC 4096u                       /* views, used in turns: 4 a step, at most 7 steps a frame */
enum { PX_FXAA, PX_EDGE, PX_WGT, PX_BLEND, PX_OCC, PX_OCCBLUR, PX_N };
enum { PT_OUT, PT_EDGE, PT_WGT, PT_OCC, PT_OCC2, PT_N };
typedef struct { ID3D12Resource* r; D3D12_RESOURCE_STATES st; u32 w, h; DXGI_FORMAT f; } PxTex;
static ID3D12RootSignature* s_px_rs; static ID3D12PipelineState *s_px_cs[PX_N], *s_px_mul; static ID3D12DescriptorHeap* s_px_heap; static u32 s_px_at;
static PxTex s_px_t[PT_N];
static volatile int s_px_aa_want, s_px_ao_want;       /* the menu */
static int s_px_aa, s_px_ao;                          /* in use: 1 FXAA, 2 SMAA; 1 normal, 2 strong */
static u32 s_px_aoat = ~0u, s_px_aaat = ~0u; static int s_px_aoslot, s_px_aoz, s_px_aaslot, s_px_aodone; static D3D12_CPU_DESCRIPTOR_HANDLE s_px_dsv, s_px_rtv;
static float s_px_cam[16]; static u32 s_px_camf; static int s_px_camok;
static u32 s_px_cnt[4];                               /* frames with occlusion, without a camera, without a light; with smoothed edges */

static int px_base(void)   /* what does not depend on a size */
{
    static int st = 0; ID3D12Device* const dv = s_d3d.device;
    if (st) return st > 0;
    st = -1;
    D3D12_DESCRIPTOR_RANGE rg[2] = {0};
    rg[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV; rg[0].NumDescriptors = 3;
    rg[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV; rg[1].NumDescriptors = 1; rg[1].OffsetInDescriptorsFromTableStart = 3;
    D3D12_ROOT_PARAMETER rp[2] = {0};
    rp[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS; rp[0].Constants.Num32BitValues = 44;
    rp[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE; rp[1].DescriptorTable.NumDescriptorRanges = 2; rp[1].DescriptorTable.pDescriptorRanges = rg;
    D3D12_STATIC_SAMPLER_DESC sm[2] = {0};
    for (int i = 0; i < 2; i++) { sm[i].Filter = i ? D3D12_FILTER_MIN_MAG_MIP_POINT : D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT; sm[i].AddressU = sm[i].AddressV = sm[i].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sm[i].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER; sm[i].MaxLOD = D3D12_FLOAT32_MAX; sm[i].ShaderRegister = (UINT)i; }
    D3D12_ROOT_SIGNATURE_DESC rd = {0}; rd.NumParameters = 2; rd.pParameters = rp; rd.NumStaticSamplers = 2; rd.pStaticSamplers = sm;
    ID3DBlob *b = NULL, *e = NULL; HRESULT hr = D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &b, &e);
    if (SUCCEEDED(hr)) hr = dv->lpVtbl->CreateRootSignature(dv, 0, b->lpVtbl->GetBufferPointer(b), b->lpVtbl->GetBufferSize(b), &IID_ID3D12RootSignature, (void**)&s_px_rs);
    if (b) b->lpVtbl->Release(b);
    if (e) e->lpVtbl->Release(e);
    static const struct { const void* p; size_t n; } cs[PX_N] = { { k_cs_fxaa, sizeof k_cs_fxaa }, { k_cs_smaa_edges, sizeof k_cs_smaa_edges }, { k_cs_smaa_weights, sizeof k_cs_smaa_weights },
        { k_cs_smaa_blend, sizeof k_cs_smaa_blend }, { k_cs_ao, sizeof k_cs_ao }, { k_cs_ao_blur, sizeof k_cs_ao_blur } };
    for (int i = 0; i < PX_N && SUCCEEDED(hr); i++) {
        D3D12_COMPUTE_PIPELINE_STATE_DESC cd = {0}; cd.pRootSignature = s_px_rs; cd.CS.pShaderBytecode = cs[i].p; cd.CS.BytecodeLength = cs[i].n;
        hr = dv->lpVtbl->CreateComputePipelineState(dv, &cd, &IID_ID3D12PipelineState, (void**)&s_px_cs[i]); }
    if (SUCCEEDED(hr)) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd; memset(&pd, 0, sizeof pd); pd.pRootSignature = s_px_rs;
        pd.VS.pShaderBytecode = k_vs_full; pd.VS.BytecodeLength = sizeof k_vs_full; pd.PS.pShaderBytecode = k_ps_ao; pd.PS.BytecodeLength = sizeof k_ps_ao;
        pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID; pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE; pd.SampleMask = UINT_MAX;
        pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE; pd.NumRenderTargets = 1; pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM; pd.SampleDesc.Count = 1;
        D3D12_RENDER_TARGET_BLEND_DESC* const t = &pd.BlendState.RenderTarget[0];      /* alpha = s + s * alpha */
        t->BlendEnable = TRUE; t->SrcBlend = D3D12_BLEND_ONE; t->DestBlend = D3D12_BLEND_ZERO; t->BlendOp = D3D12_BLEND_OP_ADD;
        t->SrcBlendAlpha = D3D12_BLEND_ONE; t->DestBlendAlpha = D3D12_BLEND_SRC_ALPHA; t->BlendOpAlpha = D3D12_BLEND_OP_ADD; t->RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALPHA;
        hr = dv->lpVtbl->CreateGraphicsPipelineState(dv, &pd, &IID_ID3D12PipelineState, (void**)&s_px_mul); }
    if (SUCCEEDED(hr)) {
        D3D12_DESCRIPTOR_HEAP_DESC hd = {0}; hd.NumDescriptors = PFX_DESC; hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        hr = dv->lpVtbl->CreateDescriptorHeap(dv, &hd, &IID_ID3D12DescriptorHeap, (void**)&s_px_heap); }
    if (FAILED(hr)) { fprintf(stderr, "[POSTFX] could not be set up (0x%08lX): ambient occlusion and anti-aliasing stay off%c", (unsigned long)hr, 10); return 0; }
    st = 1; return 1;
}
static void px_drop(int i) { if (s_px_t[i].r) s_px_t[i].r->lpVtbl->Release(s_px_t[i].r); memset(&s_px_t[i], 0, sizeof s_px_t[i]); }   /* GPU idle */
static int px_tex(int i, u32 w, u32 h, DXGI_FORMAT f)
{
    PxTex* const t = &s_px_t[i]; if (t->r && t->w == w && t->h == h) return 1;
    px_drop(i);
    D3D12_HEAP_PROPERTIES hp = {0}; hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd = {0}; rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; rd.Width = w; rd.Height = h; rd.DepthOrArraySize = 1; rd.MipLevels = 1; rd.Format = f; rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    const HRESULT hr = s_d3d.device->lpVtbl->CreateCommittedResource(s_d3d.device, &hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, NULL, &IID_ID3D12Resource, (void**)&t->r);
    if (FAILED(hr) || !t->r) { t->r = NULL; fprintf(stderr, "[POSTFX] no %ux%u picture (0x%08lX)%c", w, h, (unsigned long)hr, 10); return 0; }
    t->st = D3D12_RESOURCE_STATE_UNORDERED_ACCESS; t->w = w; t->h = h; t->f = f; return 1;
}
/* gfxset_tick: what the menu asks for, at the sizes in use. Render thread, recording threads and GPU idle. */
static __declspec(noinline) void pfx_apply(void)
{
    const int own = rsx_dlss_active() && !rsx_dlss_is_fsr1();             /* the upscaler smooths the edges itself */
    int aa = own ? 0 : s_px_aa_want, ao = s_px_ao_want; const u32 w = RBW, h = RBH;
    if ((aa || ao) && !px_base()) aa = ao = 0;
    if (aa && (!px_tex(PT_OUT, w, h, DXGI_FORMAT_R8G8B8A8_UNORM) || (aa == 2 && (!px_tex(PT_EDGE, w, h, DXGI_FORMAT_R8G8_UNORM) || !px_tex(PT_WGT, w, h, DXGI_FORMAT_R8G8B8A8_UNORM))))) aa = 0;
    if (ao && (!px_tex(PT_OCC, (w + 1u) / 2u, (h + 1u) / 2u, DXGI_FORMAT_R16G16_FLOAT) || !px_tex(PT_OCC2, (w + 1u) / 2u, (h + 1u) / 2u, DXGI_FORMAT_R16G16_FLOAT))) ao = 0;
    if (!aa) px_drop(PT_OUT);
    if (aa != 2) { px_drop(PT_EDGE); px_drop(PT_WGT); }
    if (!ao) { px_drop(PT_OCC); px_drop(PT_OCC2); }
    const int was = s_px_aa | s_px_ao; s_px_aa = aa; s_px_ao = ao; s_px_camok = 0; s_px_aodone = 0;
    rsx_dlss_pfx_set((ao ? 1 : 0) | (aa ? 2 : 0)); s_dlss_hk = rsx_dlss_hooks_on(); s_om_state = -1;
    static const char* const an[] = { "off", "FXAA", "SMAA" }; static const char* const on[] = { "off", "normal", "strong" };
    if (was || aa || ao || s_px_aa_want || s_px_ao_want) fprintf(stderr, "[POSTFX] anti-aliasing %s%s, ambient occlusion %s (%ux%u)%c", an[aa], own && s_px_aa_want ? " (the upscaler does it)" : "", on[ao], w, h, 10);
}
/* Shader translation: remember the light programs (any thread). */
static u32 s_px_hash[256]; static u8 s_px_unit[256]; static volatile LONG s_px_nprog;
static __declspec(noinline) void pfx_program(u32 uhash, int unit)
{
    static SRWLOCK lk = SRWLOCK_INIT; AcquireSRWLockExclusive(&lk);
    const LONG n = s_px_nprog; LONG i = 0; while (i < n && s_px_hash[i] != uhash) i++;
    if (i == n && n < 256) { s_px_hash[n] = uhash; s_px_unit[n] = (u8)unit; _ReadWriteBarrier(); s_px_nprog = n + 1; fprintf(stderr, "[POSTFX] light program %08X, normals in unit %d%c", uhash, unit, 10); }
    ReleaseSRWLockExclusive(&lk);
}

/* ---- render thread ---- */
static void px_to(ID3D12Resource* r, D3D12_RESOURCE_STATES* st, D3D12_RESOURCE_STATES to)
{
    if (*st == to) return;
    D3D12_RESOURCE_BARRIER b = {0}; b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION; b.Transition.pResource = r; b.Transition.StateBefore = *st; b.Transition.StateAfter = to;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES; cl_barrier(__LINE__, 1, &b); *st = to;
}
static D3D12_GPU_DESCRIPTOR_HANDLE px_table(ID3D12Resource* const* in, const DXGI_FORMAT* f, int n, const PxTex* out)
{
    ID3D12Device* const dv = s_d3d.device; D3D12_CPU_DESCRIPTOR_HANDLE c; D3D12_GPU_DESCRIPTOR_HANDLE g;
    RSX_D3D12_CPU_HEAP_START(s_px_heap)(s_px_heap, &c); RSX_D3D12_GPU_HEAP_START(s_px_heap)(s_px_heap, &g);
    c.ptr += (size_t)s_px_at * s_d3d.srv_inc; g.ptr += (u64)s_px_at * s_d3d.srv_inc; s_px_at = (s_px_at + 4u) % PFX_DESC;
    for (int i = 0; i < 3; i++) {
        D3D12_SHADER_RESOURCE_VIEW_DESC sv = {0}; sv.Format = i < n ? f[i] : DXGI_FORMAT_R8G8B8A8_UNORM; sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING; sv.Texture2D.MipLevels = 1;
        dv->lpVtbl->CreateShaderResourceView(dv, i < n ? in[i] : NULL, &sv, c); c.ptr += s_d3d.srv_inc; }
    D3D12_UNORDERED_ACCESS_VIEW_DESC uv = {0}; uv.Format = out ? out->f : DXGI_FORMAT_R8G8B8A8_UNORM; uv.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    dv->lpVtbl->CreateUnorderedAccessView(dv, out ? out->r : NULL, NULL, &uv, c);
    return g;
}
static void px_begin(void)
{
    ID3D12GraphicsCommandList* const cl = s_d3d.cmd_list; cl->lpVtbl->SetDescriptorHeaps(cl, 1, &s_px_heap); cl->lpVtbl->SetComputeRootSignature(cl, s_px_rs);
}
/* one compute step: in -> out, which is left readable */
static void px_run(int p, const float* k, ID3D12Resource* const* in, const DXGI_FORMAT* f, int n, int out)
{
    ID3D12GraphicsCommandList* const cl = s_d3d.cmd_list; PxTex* const o = &s_px_t[out];
    px_to(o->r, &o->st, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    cl->lpVtbl->SetPipelineState(cl, s_px_cs[p]); cl->lpVtbl->SetComputeRoot32BitConstants(cl, 0, 44, k, 0);
    cl->lpVtbl->SetComputeRootDescriptorTable(cl, 1, px_table(in, f, n, o)); cl->lpVtbl->Dispatch(cl, (o->w + 7u) / 8u, (o->h + 7u) / 8u, 1);
    px_to(o->r, &o->st, (D3D12_RESOURCE_STATES)(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
}
/* the replay's own bindings again (as hn_scene); everything a draw binds is void for the caller */
static void px_finish(void)
{
    ID3D12GraphicsCommandList* const cl = s_d3d.cmd_list;
    cl->lpVtbl->SetGraphicsRootSignature(cl, s_d3d.vp_root_sig);
    ID3D12DescriptorHeap* heaps[] = { s_d3d.srv_heap, s_d3d.samp_heap }; cl->lpVtbl->SetDescriptorHeaps(cl, s_d3d.samp_heap ? 2 : 1, heaps);
    cl->lpVtbl->IASetPrimitiveTopology(cl, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST); cmd_state_reset(); rsx_gq_step(0);
}
#define PX_READ ((D3D12_RESOURCE_STATES)(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE))
/* the edges of a display buffer. Leaves every binding but the targets void */
static __declspec(noinline) void pfx_aa_run(int slot)
{
    if (!s_px_aa) return;
    OffRT* const s = &s_d3d.off_rt[slot]; ID3D12GraphicsCommandList* const cl = s_d3d.cmd_list; const PxTex* const o = &s_px_t[PT_OUT];
    if (!s->res || s->w != o->w || s->h != o->h || s->dxgi != (u32)DXGI_FORMAT_R8G8B8A8_UNORM) return;
    rsx_gq_step(GS_AA); s_px_cnt[3]++;
    float k[44]; memset(k, 0, sizeof k); k[32] = (float)o->w; k[33] = (float)o->h; k[34] = 1.0f / k[32]; k[35] = 1.0f / k[33];
    const D3D12_RESOURCE_STATES was = s->st; const DXGI_FORMAT f[2] = { DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM };
    px_to(s->res, &s->st, PX_READ); px_begin();
    if (s_px_aa == 1) { k[36] = 0.04f; k[37] = 0.125f; k[38] = 0.75f; px_run(PX_FXAA, k, &s->res, f, 1, PT_OUT); }
    else {
        ID3D12Resource* const two[2] = { s->res, s_px_t[PT_WGT].r }; const DXGI_FORMAT fe = DXGI_FORMAT_R8G8_UNORM;
        k[36] = 0.07f; px_run(PX_EDGE, k, &s->res, f, 1, PT_EDGE);
        k[36] = 32.0f; px_run(PX_WGT, k, &s_px_t[PT_EDGE].r, &fe, 1, PT_WGT); px_run(PX_BLEND, k, two, f, 2, PT_OUT); }
    px_to(o->r, &s_px_t[PT_OUT].st, D3D12_RESOURCE_STATE_COPY_SOURCE); px_to(s->res, &s->st, D3D12_RESOURCE_STATE_COPY_DEST);
    cl->lpVtbl->CopyResource(cl, s->res, o->r); px_to(s->res, &s->st, was);
    px_finish();
}
static void px_ao_run(void)
{
    ID3D12GraphicsCommandList* const cl = s_d3d.cmd_list; OffRT* const nr = &s_d3d.off_rt[s_px_aoslot]; ZSurf* const z = &s_zs[s_px_aoz]; const PxTex* const a = &s_px_t[PT_OCC];
    rsx_gq_step(GS_AO); s_px_cnt[0]++; s_px_aodone = 1;
    float k[44]; double inv[16]; memset(k, 0, sizeof k); memcpy(k, s_px_cam, 64); rsx_dlss_objmv_inverse(s_px_cam, inv); for (int i = 0; i < 16; i++) k[16 + i] = (float)inv[i];
    k[32] = (float)nr->w; k[33] = (float)nr->h; k[34] = 1.0f / k[32]; k[35] = 1.0f / k[33];
    /* radius (cm), strength (power), largest radius (pixels at 1080p), light left in the deepest corner, how much thin things let through */
    static const float look[2][5] = { { 90.0f, 1.0f, 90.0f, 0.30f, 0.25f }, { 130.0f, 1.5f, 120.0f, 0.25f, 0.25f } };
    static float set[5]; static int own = -1, age = 0; static const char* file = NULL;
    if (own < 0) { file = getenv("PFX_AO"); own = 0; }
    if (file && !(age++ & 15)) { FILE* const q = fopen(file, "r"); if (q) { own = fscanf(q, "%f,%f,%f,%f,%f", &set[0], &set[1], &set[2], &set[3], &set[4]) == 5; fclose(q); } }   /* tests: a file with other values */
    const float* const v = own ? set : look[s_px_ao == 2];
    k[36] = v[0]; k[37] = v[1]; k[38] = v[2] * (float)a->h / 540.0f; k[42] = v[3]; k[43] = v[4];
    k[39] = 2.0f / ((float)a->h * sqrtf(k[4] * k[4] + k[5] * k[5] + k[6] * k[6])); k[40] = (float)a->w; k[41] = (float)a->h;
    const D3D12_RESOURCE_STATES ns = nr->st, zst = z->st; const DXGI_FORMAT fz[2] = { DXGI_FORMAT_R24_UNORM_X8_TYPELESS, DXGI_FORMAT_R8G8B8A8_UNORM }, fh = DXGI_FORMAT_R16G16_FLOAT, f2[2] = { fz[0], fh };
    ID3D12Resource* const in[2] = { z->res, nr->res };
    zs_init_if_needed(s_px_aoz); zs_transition(s_px_aoz, PX_READ); off_rt_transition(s_px_aoslot, PX_READ); px_begin();
    px_run(PX_OCC, k, in, fz, 2, PT_OCC); px_run(PX_OCCBLUR, k, &s_px_t[PT_OCC].r, &fh, 1, PT_OCC2);
    ID3D12Resource* const up[2] = { z->res, s_px_t[PT_OCC2].r };
    off_rt_transition(s_px_aoslot, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const D3D12_CPU_DESCRIPTOR_HANDLE rh = off_rt_rtv(s_px_aoslot); cl->lpVtbl->OMSetRenderTargets(cl, 1, &rh, FALSE, NULL);
    const D3D12_VIEWPORT vp = { 0, 0, k[32], k[33], 0.0f, 1.0f }; const D3D12_RECT sc = { 0, 0, (LONG)nr->w, (LONG)nr->h };
    cmd_state_reset(); cmd_rect(&vp, &sc); cl->lpVtbl->SetGraphicsRootSignature(cl, s_px_rs); cl->lpVtbl->SetPipelineState(cl, s_px_mul);
    cl->lpVtbl->IASetPrimitiveTopology(cl, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST); k[36] = 1.0f;
    cl->lpVtbl->SetGraphicsRoot32BitConstants(cl, 0, 44, k, 0); cl->lpVtbl->SetGraphicsRootDescriptorTable(cl, 1, px_table(up, f2, 2, NULL)); cl->lpVtbl->DrawInstanced(cl, 3, 1, 0, 0);
    off_rt_transition(s_px_aoslot, ns); zs_transition(s_px_aoz, zst);
    px_finish();
}
static void px_targets(int rt, const int* m, int zs)   /* the ones the replay has bound */
{
    if (rt < -1 || rt >= MAX_OFF_RTS) return;
    D3D12_CPU_DESCRIPTOR_HANDLE rh[4]; UINT n = 1; rh[0] = rt >= 0 ? off_rt_rtv(rt) : s_px_rtv;
    for (int i = 0; i < 3 && m[i] >= 0; i++) rh[n++] = off_rt_rtv(m[i]);
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv = zs >= 0 ? zs_dsv(zs) : s_px_dsv; s_d3d.cmd_list->lpVtbl->OMSetRenderTargets(s_d3d.cmd_list, n, rh, FALSE, &dsv);
}
/* rs_step, before draw d. 1 = every binding but the targets is void */
static __declspec(noinline) int pfx_at(u32 d, int rt, const int* m, int zs)
{
    const int ao = d == s_px_aoat, aa = d == s_px_aaat;
    if (ao) { s_px_aoat = ~0u; px_ao_run(); }
    if (aa) { s_px_aaat = ~0u; pfx_aa_run(s_px_aaslot); }
    px_targets(rt, m, zs);
    return 1;
}
static __declspec(noinline) void pfx_end(void)   /* behind the replay: no draw came after the composite */
{
    if (s_px_aaat != ~0u) { s_px_aaat = ~0u; pfx_aa_run(s_px_aaslot); }
    if (s_rf_present) s_px_aodone = 0;
    static u32 n; if ((s_px_aa || s_px_ao) && s_rf_present && ++n % 3600u == 0u)
        fprintf(stderr, "[POSTFX] last 3600 frames: occlusion in %u (%u without a camera, %u without a light), edges smoothed in %u%c", s_px_cnt[0], s_px_cnt[1], s_px_cnt[2], s_px_cnt[3], 10), memset(s_px_cnt, 0, sizeof s_px_cnt);
}
/* before the replay (after hn_plan). comp: the composite in execution order */
static __declspec(noinline) void pfx_plan(D3D12_CPU_DESCRIPTOR_HANDLE dsv, D3D12_CPU_DESCRIPTOR_HANDLE rtv)
{
    s_px_aoat = s_px_aaat = ~0u; s_px_dsv = dsv; s_px_rtv = rtv; u32 comp = ~0u;
    if (s_px_aa && s_hn != 1) { const u32 rc = rsx_dlss_pfx_composite(); if (rc != ~0u) for (u32 d = 0; d < s_rf_count && d < MAX_DRAWS; d++) if (s_rf_map[d] == rc) { comp = d; break; } }
    if (comp != ~0u) { const int s = hn_slot_of(&RFD(comp)); if (s >= 0 && s < MAX_OFF_RTS) { s_px_aaat = comp + 1u; s_px_aaslot = s; } }   /* s_hn == 1: hn_scene does it before FSR 1.0 */
    const LONG np = s_px_nprog;
    if (!s_px_ao || !np) return;
    float m[16]; if (rsx_dlss_exec_cam(m)) { memcpy(s_px_cam, m, sizeof m); s_px_camf = s_rf_frame_no; s_px_camok = 1; }   /* half a frame has none yet: the last one */
    if (!s_px_camok || s_rf_frame_no - s_px_camf > 30u) { s_px_cnt[1]++; return; }
    int slot = -1, z = -1; u32 first = ~0u;
    for (u32 d = 0; d < s_rf_count && d < MAX_DRAWS; d++) {
        const D3D12DrawRecord* const dr = &RFD(d);
        if (dr->vertex_count > 6u || !dr->is_vp || dr->is_clear || !dr->fp_meta_valid) continue;
        const u32 uh = dr->fp_code_hash ^ 0xB0FFE7EDu; LONG i = 0; while (i < np && s_px_hash[i] != uh) i++;
        if (i == np) continue;
        int s = dr->tex_rt[s_px_unit[i]];
        if (s < 0 && dr->srv_src_frame == s_rf_frame_no && dr->srv_src < d) s = RFD(dr->srv_src).tex_rt[s_px_unit[i]];      /* it binds the textures of an earlier draw: that one knows the surfaces */
        if (s < 0 || s >= MAX_OFF_RTS || !s_d3d.off_rt[s].res || s_d3d.off_rt[s].w != RBW || s_d3d.off_rt[s].h != RBH || s_d3d.off_rt[s].dxgi != (u32)DXGI_FORMAT_R8G8B8A8_UNORM) continue;
        if (slot < 0) {
            z = zs_get(dr->zeta_off ? dr->zeta_off : rsx_dlss_exec_zeta(), s_d3d.width, s_d3d.height);
            if (z < 0 || !s_zs[z].res || s_zs[z].w != RBW || s_zs[z].h != RBH) return;
            slot = s; first = d; }
        else if (s != slot) continue;
        ((float*)fcb_cpu(s_rf_parity, dr->fcb_slot))[3] = 1.0f;          /* rsx_b1_pre[0].w: the alpha holds the finished factor */
    }
    if (slot < 0) { s_px_cnt[2]++; return; }
    s_px_aoslot = slot; s_px_aoz = z;
    if (!s_px_aodone) s_px_aoat = first;                                  /* the frame's other half did it already */
}
