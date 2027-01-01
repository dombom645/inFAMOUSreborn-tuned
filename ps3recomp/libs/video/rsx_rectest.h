/* rsx_rectest.h (local, 2026-12-30): test only, REC_SPLIT_CHECK=1. The old record loop writes the whole frame as before and that is what
 * is submitted; the workers record the same runs next to it into lists nobody submits. Every command list of the test gets a copy of its
 * function table that notes what is bound; at each draw the whole state is kept. Then old against new, draw by draw, field by field.
 * REC_SPLIT_FAULT=<n>: every n-th draw of the workers' side is noted wrongly in one field: the check has to find those. */
typedef struct { u32 kind, a[5]; u64 pso, rsig, heap[2], t1, t3, c0, c2, rt[4], dsv, arg, off; u32 nrt, topo, sref, nvb; float db[2]; D3D12_VIEWPORT vp; D3D12_RECT sc; D3D12_VERTEX_BUFFER_VIEW vb[2]; D3D12_INDEX_BUFFER_VIEW ib; } RtSt;
typedef struct { ID3D12GraphicsCommandList* cl; const ID3D12GraphicsCommandListVtbl* org; union { ID3D12GraphicsCommandListVtbl v; void* p[160]; } vt; RtSt s; RtSt* log; u32* at; u32 d; } RtList;
static RtList* s_rt_l[RS_MAX + 4]; static volatile LONG s_rt_n; static RtSt *s_rt_old, *s_rt_new; static u32 *s_rt_oat, *s_rt_nat, s_rt_stamp; static int s_rt_fault, s_rt_mode;   /* REC_SPLIT_CHECK: 1 = every frame, 2 = in turns with frames that are really split */
static RtList* rt_of(ID3D12GraphicsCommandList* c) { const LONG n = s_rt_n; for (LONG i = 0; i < n; i++) if (s_rt_l[i] && s_rt_l[i]->cl == c) return s_rt_l[i]; __debugbreak(); return NULL; }
#define RT_H RtList* const L = rt_of(c); RtSt* const s = &L->s; (void)s
static void rt_draw(RtList* L, u32 kind) { RtSt* const s = &L->s; s->kind = kind; const u32 d = L->at == s_rt_oat ? s_rs_trd : L->d++; if (d < MAX_DRAWS && L->log) { L->log[d] = *s; L->at[d] = s_rt_stamp; } }
static void STDMETHODCALLTYPE rt_pso(ID3D12GraphicsCommandList* c, ID3D12PipelineState* p) { RT_H; s->pso = (u64)(size_t)p; L->org->SetPipelineState(c, p); }
static void STDMETHODCALLTYPE rt_vp(ID3D12GraphicsCommandList* c, UINT n, const D3D12_VIEWPORT* v) { RT_H; s->vp = v[0]; L->org->RSSetViewports(c, n, v); }
static void STDMETHODCALLTYPE rt_sc(ID3D12GraphicsCommandList* c, UINT n, const D3D12_RECT* v) { RT_H; s->sc = v[0]; L->org->RSSetScissorRects(c, n, v); }
static void STDMETHODCALLTYPE rt_om(ID3D12GraphicsCommandList* c, UINT n, const D3D12_CPU_DESCRIPTOR_HANDLE* r, BOOL one, const D3D12_CPU_DESCRIPTOR_HANDLE* z) { RT_H; s->nrt = n; for (UINT i = 0; i < 4; i++) s->rt[i] = i < n ? r[one ? 0 : i].ptr : 0; s->dsv = z ? z->ptr : 0; L->org->OMSetRenderTargets(c, n, r, one, z); }
static void STDMETHODCALLTYPE rt_ref(ID3D12GraphicsCommandList* c, UINT r) { RT_H; s->sref = r; L->org->OMSetStencilRef(c, r); }
static void STDMETHODCALLTYPE rt_topo(ID3D12GraphicsCommandList* c, D3D12_PRIMITIVE_TOPOLOGY t) { RT_H; s->topo = (u32)t; L->org->IASetPrimitiveTopology(c, t); }
static void STDMETHODCALLTYPE rt_rsig(ID3D12GraphicsCommandList* c, ID3D12RootSignature* r) { RT_H; if (s->rsig != (u64)(size_t)r) s->t1 = s->t3 = s->c0 = s->c2 = 0; s->rsig = (u64)(size_t)r; L->org->SetGraphicsRootSignature(c, r); }
static void STDMETHODCALLTYPE rt_heaps(ID3D12GraphicsCommandList* c, UINT n, ID3D12DescriptorHeap* const* h) { RT_H; s->heap[0] = (u64)(size_t)h[0]; s->heap[1] = n > 1 ? (u64)(size_t)h[1] : 0; L->org->SetDescriptorHeaps(c, n, h); }
static void STDMETHODCALLTYPE rt_tab(ID3D12GraphicsCommandList* c, UINT i, D3D12_GPU_DESCRIPTOR_HANDLE h) { RT_H; if (i == 1) s->t1 = h.ptr; else if (i == 3) s->t3 = h.ptr; L->org->SetGraphicsRootDescriptorTable(c, i, h); }
static void STDMETHODCALLTYPE rt_cbv(ID3D12GraphicsCommandList* c, UINT i, D3D12_GPU_VIRTUAL_ADDRESS a) { RT_H; if (i == 0) s->c0 = a; else if (i == 2) s->c2 = a; L->org->SetGraphicsRootConstantBufferView(c, i, a); }
static void STDMETHODCALLTYPE rt_vb(ID3D12GraphicsCommandList* c, UINT b, UINT n, const D3D12_VERTEX_BUFFER_VIEW* v) { RT_H; for (UINT i = 0; i < n && b + i < 2; i++) s->vb[b + i] = v[i]; L->org->IASetVertexBuffers(c, b, n, v); }
static void STDMETHODCALLTYPE rt_ib(ID3D12GraphicsCommandList* c, const D3D12_INDEX_BUFFER_VIEW* v) { RT_H; s->ib = *v; L->org->IASetIndexBuffer(c, v); }
static void STDMETHODCALLTYPE rt_di(ID3D12GraphicsCommandList* c, UINT v, UINT n, UINT a, UINT b) { RT_H; s->a[0] = v; s->a[1] = n; s->a[2] = a; s->a[3] = b; s->a[4] = 0; s->arg = s->off = 0; rt_draw(L, 1); L->org->DrawInstanced(c, v, n, a, b); }
static void STDMETHODCALLTYPE rt_dii(ID3D12GraphicsCommandList* c, UINT v, UINT n, UINT a, INT b, UINT e) { RT_H; s->a[0] = v; s->a[1] = n; s->a[2] = a; s->a[3] = (u32)b; s->a[4] = e; s->arg = s->off = 0; rt_draw(L, 2); L->org->DrawIndexedInstanced(c, v, n, a, b, e); }
static void STDMETHODCALLTYPE rt_ei(ID3D12GraphicsCommandList* c, ID3D12CommandSignature* g, UINT n, ID3D12Resource* r, UINT64 o, ID3D12Resource* k, UINT64 ko) { RT_H; memset(s->a, 0, sizeof s->a); s->a[0] = n; s->a[1] = (u32)(size_t)g; s->arg = (u64)(size_t)r; s->off = o; rt_draw(L, 3); L->org->ExecuteIndirect(c, g, n, r, o, k, ko); }
static void STDMETHODCALLTYPE rt_db(ID3D12GraphicsCommandList1* c1, FLOAT a, FLOAT b) { ID3D12GraphicsCommandList* const c = (ID3D12GraphicsCommandList*)c1; RT_H; s->db[0] = a; s->db[1] = b; ((const ID3D12GraphicsCommandList1Vtbl*)L->org)->OMSetDepthBounds(c1, a, b); }
/* a list that was just reset: its own function table (the runtime may have given it another one) and an empty state */
static void rt_attach(ID3D12GraphicsCommandList* c, int job, u32 first)
{
    if (!s_rt_old) { s_rt_new = (RtSt*)calloc(MAX_DRAWS, sizeof(RtSt)); s_rt_oat = (u32*)calloc(MAX_DRAWS, 4); s_rt_nat = (u32*)calloc(MAX_DRAWS, 4); _ReadWriteBarrier(); s_rt_old = (RtSt*)calloc(MAX_DRAWS, sizeof(RtSt)); }   /* the first call is the render thread's (cl_begin) */
    RtList* L = NULL; for (LONG i = 0; i < s_rt_n; i++) if (s_rt_l[i] && s_rt_l[i]->cl == c) L = s_rt_l[i];
    if (!L) { L = (RtList*)calloc(1, sizeof *L); L->cl = c; const LONG k = InterlockedIncrement(&s_rt_n) - 1; if (k >= (LONG)(sizeof s_rt_l / sizeof *s_rt_l)) __debugbreak(); s_rt_l[k] = L; }
    if (c->lpVtbl != &L->vt.v) {
        L->org = c->lpVtbl; memcpy(L->vt.p, (const void*)L->org, sizeof(ID3D12GraphicsCommandList2Vtbl)); for (size_t i = sizeof(ID3D12GraphicsCommandList2Vtbl) / 8; i < 80; i++) L->vt.p[i] = ((void* const*)L->org)[i];
        ID3D12GraphicsCommandListVtbl* const v = &L->vt.v;
        v->SetPipelineState = rt_pso; v->RSSetViewports = rt_vp; v->RSSetScissorRects = rt_sc; v->OMSetRenderTargets = rt_om; v->OMSetStencilRef = rt_ref; v->IASetPrimitiveTopology = rt_topo; v->SetGraphicsRootSignature = rt_rsig;
        v->SetDescriptorHeaps = rt_heaps; v->SetGraphicsRootDescriptorTable = rt_tab; v->SetGraphicsRootConstantBufferView = rt_cbv; v->IASetVertexBuffers = rt_vb; v->IASetIndexBuffer = rt_ib; v->DrawInstanced = rt_di; v->DrawIndexedInstanced = rt_dii; v->ExecuteIndirect = rt_ei;
        ((ID3D12GraphicsCommandList1Vtbl*)v)->OMSetDepthBounds = rt_db; c->lpVtbl = v; }
    memset(&L->s, 0, sizeof L->s); L->s.db[1] = 1.0f; L->log = job ? s_rt_new : s_rt_old; L->at = job ? s_rt_nat : s_rt_oat; L->d = first;
    if (!job) s_rt_stamp++;
}
static u64 s_rt_cmp, s_rt_bad, s_rt_kind[4], s_rt_plant;
static void rt_compare(u32 a, u32 b)
{
    for (u32 d = a; d < b; d++) {
        const RtSt* const o = &s_rt_old[d]; RtSt x = s_rt_new[d]; const RtSt* const n = &x; const D3D12DrawRecord* const dr = &RFD(d); const char* w = NULL;
        if (s_rt_fault && (d + s_rf_frame_no * 7u) % (u32)s_rt_fault == 0) { s_rt_plant++; switch (s_rt_plant % 12u) { case 0: x.sref ^= 1; break; case 1: x.pso ^= 8; break; case 2: x.t1 += 32; break; case 3: x.c0 += 256; break; case 4: x.c2 += 256; break; case 5: x.vp.Width += 1; break;
            case 6: x.vb[0].StrideInBytes += 4; break; case 7: x.a[0]++; break; case 8: x.sc.right++; break; case 9: x.t3 += 32; break; case 10: x.rt[0]++; break; default: x.dsv++; } }
        s_rt_cmp++; if (o->kind < 4) s_rt_kind[o->kind]++;
        if (s_rt_oat[d] != s_rt_stamp) w = "the old path did not draw it"; else if (s_rt_nat[d] != s_rt_stamp) w = "the new path did not draw it";
        else if (o->kind != n->kind || memcmp(o->a, n->a, sizeof o->a) || o->arg != n->arg || o->off != n->off) w = "arguments";
        else if (o->pso != n->pso) w = "pipeline"; else if (o->rsig != n->rsig || o->heap[0] != n->heap[0] || o->heap[1] != n->heap[1]) w = "root signature or heaps";
        else if (o->t1 != n->t1) w = "textures"; else if (o->t3 != n->t3) w = "samplers"; else if (o->c0 != n->c0) w = "vertex constants"; else if (o->c2 != n->c2) w = "fragment constants";
        else if (o->nrt != n->nrt || memcmp(o->rt, n->rt, sizeof o->rt) || o->dsv != n->dsv) w = "targets"; else if (o->topo != n->topo) w = "topology"; else if (o->sref != n->sref) w = "stencil reference";
        else if (((dr->cull >> 24) & 1u) && memcmp(o->db, n->db, sizeof o->db)) w = "depth bounds"; else if (memcmp(&o->vp, &n->vp, sizeof o->vp)) w = "viewport"; else if (memcmp(&o->sc, &n->sc, sizeof o->sc)) w = "scissor";
        else if (memcmp(&o->vb[0], &n->vb[0], sizeof o->vb[0]) || (o->kind == 3 && memcmp(&o->vb[1], &n->vb[1], sizeof o->vb[1]))) w = "vertex buffer"; else if (o->kind != 1 && memcmp(&o->ib, &n->ib, sizeof o->ib)) w = "index buffer";
        if (w && s_rt_bad++ < 24) fprintf(stderr, "[REC_CHECK] DIFFERENT, draw %u of %u (frame %u): %s%c", d, s_rf_count, s_rf_frame_no, w, 10);
    }
}
static void rt_report(void)
{
    static u32 n; if (++n % 20u) return;
    fprintf(stderr, "[REC_CHECK] %llu draws compared (%llu plain, %llu indexed, %llu shadow lists), %llu different, %llu mistakes made on purpose%c", (unsigned long long)s_rt_cmp, (unsigned long long)s_rt_kind[1], (unsigned long long)s_rt_kind[2], (unsigned long long)s_rt_kind[3], (unsigned long long)s_rt_bad, (unsigned long long)s_rt_plant, 10);
}
