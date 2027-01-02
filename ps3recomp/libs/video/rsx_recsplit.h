/* rsx_recsplit.h (local, 2026-12-30): a frame's drawing commands written by several threads. Included by rsx_d3d12_backend.c only.
 *
 * At the tower in the Warren the render thread is the limit: 30,000 draws a frame, half of its 10 ms go into writing them into one
 * command list. Most of them come in long runs: the same targets, no clear, no copy, no change of a resource's state, every texture
 * plain. What such a run records depends on its records alone. So:
 *   rs_flags  (prep workers)   what one record says about itself
 *   rs_note   (prepass)        strings the plain ones together
 * REC_SPLIT_NOTE: what render_frame_exec and prep_run call here is noinline and they have no branch of their own for it, so their profile
 * stays valid (it is thrown away when the control flow changes). Check: compile the backend with -Wbackend-plugin instead of
 * -Wno-backend-plugin; a "hash mismatch" for one of the two means the profile no longer counts. After a new profile this does not matter.
 *   rs_plan   (before the record loop)  leaves out the draws other code waits for, cuts long runs into parts
 *   rs_hand   (record loop)    the run's first draw was recorded the normal way, with everything a change of target needs. The list
 *                              ends there, the rest of the run goes into lists of its own, and the render thread goes on in a new
 *                              list behind the run
 *   rs_job_run (rsx_recrun.h)  records one part; the prep workers do it, or the render thread when nobody has taken it
 *   rs_collect (cl_end)        all lists in the old order, one submit
 * No threads of its own. Off: REC_SPLIT=0; in a running game LIVE_AB sw:262144. REC_SPLIT_STAT=1 prints what the runs look like. */
#define RS_MAX 40u                /* parts in one frame */
#define RS_MIN 320u               /* shorter runs stay where they are: a cut costs about as much as 100 draws */
#define RS_PART 1536u             /* longer ones are cut, so that several threads can work on them */
enum { RS_PLAIN = 1, RS_SAME = 2, RS_SMALL = 4, RS_DIRTY = 8, RS_STK = 16 };
typedef struct __attribute__((aligned(64))) {
    volatile LONG state;          /* 0 free, 1 to be done, 2 taken, 3 done */
    u32 a, b, fi; HRESULT hr; UINT nrt;
    ID3D12GraphicsCommandList* cl; ID3D12GraphicsCommandList1* cl1; ID3D12CommandAllocator* al[FRAME_COUNT];
    D3D12_CPU_DESCRIPTOR_HANDLE rh[4], dsv; u64 srv, samp;
    float tw, th, vx, vy; int von;
} RsJob;
typedef struct { u32 a, b, fl; } RsRun;
static RsJob s_rsj[RS_MAX]; static volatile LONG s_rs_njob;            /* parts handed out in this exec */
static ID3D12GraphicsCommandList* s_rs_main[RS_MAX + 2]; static u32 s_rs_cur;   /* the render thread's own lists; [0] = the one it always had */
static ID3D12CommandList* s_rs_seq[2 * RS_MAX + 4]; static u32 s_rs_nseq;
static RsRun s_rs_run[RS_MAX]; static u32 s_rs_nrun; static int s_rs_active, s_rs_stat = -1;
static volatile LONG s_rs_by_w, s_rs_by_rt; static u64 s_rs_draws, s_rs_all, s_rs_parts, s_rs_wait, s_rs_why[8]; static u32 s_rs_hist[8];
/* What the render thread touches at every draw, in lines of its own, away from what the other threads read (a precaution: no difference was measured) */
static struct __attribute__((aligned(128))) { volatile u64 v; volatile int sm; u32 i, at, fi, trd, a, z, fl; u64 srv, samp; D3D12_CPU_DESCRIPTOR_HANDLE dsv; char pad[128]; } s_rsr;
#define s_rs_void s_rsr.v
#define s_rs_small s_rsr.sm
#define s_rs_i s_rsr.i
#define s_rs_at s_rsr.at
#define s_rs_fi s_rsr.fi
#define s_rs_trd s_rsr.trd
#define s_rs_a s_rsr.a
#define s_rs_z s_rsr.z
#define s_rs_fl s_rsr.fl
#define s_rs_srv s_rsr.srv
#define s_rs_samp s_rsr.samp
#define s_rs_dsv s_rsr.dsv
static int s_rs_tr = 0;   /* REC_SPLIT_CHECK */
static void rs_job_run(RsJob* j);
#include "rsx_rectest.h"

static __declspec(noinline) u32 rs_flags(const PrepJob* j, const D3D12DrawRecord* dr, const PrepEnt* e)
{
    if (g_lab_sw & 262144) return 0;
    const D3D12DrawRecord* const p = &j->recs[e->prev]; const u32 frame = j->frame; const int first = dr == &j->recs[j->map[0]];
    const u32 c = dr->cull; u32 f = 0;
    if (dr->rt_off && dr->fp_addr && !(dr->blend_key & (3u << 27)) && !(dr->blend && (c & 0x8300u) == 0x8300u) && !lsk_is_coarse(dr)) f = RS_PLAIN;
    if (dr->vp_w && dr->vp_w < s_d3d.width) { if (dr->vp_h && dr->vp_h <= s_d3d.height) f = 0; else f |= RS_SMALL; }   /* subvp_note would keep that one */
    if (dr->sd_stamp == frame) ;                                      /* the record loop does not mark the depth surface for a shadow list */
    else if (!(c & 0x8000u) || (c & 0x300u) == 0x300u) f |= RS_DIRTY;
    else if (c >> 16 & 0xFFu) f |= RS_STK;
    if (!first && p->is_vp && !p->is_clear && p->rt_off == dr->rt_off && p->disp_off == dr->disp_off && p->rt_w == dr->rt_w && p->rt_h == dr->rt_h && p->rt_fmt == dr->rt_fmt &&
        p->rt_mrt[0] == dr->rt_mrt[0] && p->rt_mrt[1] == dr->rt_mrt[1] && p->rt_mrt[2] == dr->rt_mrt[2] && p->zeta_off == dr->zeta_off && p->zw == dr->zw && p->zh == dr->zh) f |= RS_SAME;
    return f;
}
/* the record loop marks the depth surface as changed for these as well (its test, word for word) */
static __declspec(noinline) int rs_stk_dirty(u32 cull)
{
    const u32 si = (cull >> 16) & 0xFFu;
    return zconv_stencil_on() && (cull & 0x8000u) && si && (int)si < s_stk_n && s_stk[si].wmask &&
        (s_stk[si].zpass[0] != D3D12_STENCIL_OP_KEEP || s_stk[si].zfail[0] != D3D12_STENCIL_OP_KEEP || s_stk[si].fail[0] != D3D12_STENCIL_OP_KEEP ||
         s_stk[si].zpass[1] != D3D12_STENCIL_OP_KEEP || s_stk[si].zfail[1] != D3D12_STENCIL_OP_KEEP || s_stk[si].fail[1] != D3D12_STENCIL_OP_KEEP);
}
static __declspec(noinline) void rs_close(void)
{
    const u32 n = s_rs_z - s_rs_a; s_rs_fl &= ~0x80000000u;
    if (s_rs_stat > 0 && n) { u32 k = 0; while (k < 7u && (32u << k) <= n) k++; s_rs_hist[k] += n; }
    if (n > RS_MIN) {
        u32 at = s_rs_nrun; if (at == RS_MAX) { at = 0; for (u32 i = 1; i < RS_MAX; i++) if (s_rs_run[i].b - s_rs_run[i].a < s_rs_run[at].b - s_rs_run[at].a) at = i;   /* full: the shortest goes */
            if (s_rs_run[at].b - s_rs_run[at].a >= n) return;
            memmove(&s_rs_run[at], &s_rs_run[at + 1], (RS_MAX - 1u - at) * sizeof(RsRun)); at = RS_MAX - 1u; } else s_rs_nrun++;
        s_rs_run[at].a = s_rs_a; s_rs_run[at].b = s_rs_z; s_rs_run[at].fl = s_rs_fl; }
}
/* prepass, in stream order: draw d is plain in every respect the prepass knows about. chained: the record before it is the one it was compared with */
static __forceinline void rs_note(u32 d, u32 f, const D3D12DrawRecord* dr, int chained)
{
    if (!(f & RS_PLAIN)) return;                                      /* the run ends by itself: the next plain one does not follow on */
    if (__builtin_expect((f & (RS_STK | RS_DIRTY)) == RS_STK && !(s_rs_fl & RS_DIRTY), 0) && rs_stk_dirty(dr->cull)) f |= RS_DIRTY;
    if ((s_rs_fl & 0x80000000u) && s_rs_z == d && (f & RS_SAME) && chained) { s_rs_z = d + 1u; s_rs_fl |= f; return; }
    if (s_rs_fl & 0x80000000u) rs_close();
    s_rs_a = d; s_rs_z = d + 1u; s_rs_fl = f | 0x80000000u;
}
/* a draw whose textures are a window known already */
static __declspec(noinline) void rs_note_known(u32 d, const PrepEnt* e, const D3D12DrawRecord* dr)
{
    if (!s_rs_active) return;
    rs_note(d, e->pad, dr, d && s_rf_map[d - 1] == e->prev);
    if (__builtin_expect(s_rs_stat > 0, 0)) { s_rs_why[0]++; if (!(e->pad & RS_PLAIN)) s_rs_why[6]++; }
}
/* a window just filled is as plain when it reads no target */
static __declspec(noinline) void rs_note_filled(u32 d, const PrepEnt* e, const D3D12DrawRecord* dr)
{
    if (!e || !s_rs_active) return;
    const int k = rf_tex_rt_first(dr) < RSX_D3D_TEX_UNITS ? 2 : dr->zsamp_zs >= 0 ? 3 : dr->shkey ? 4 : !dr->pso_memo ? 5 : 0;
    if (!k) rs_note(d, e->pad, dr, d && s_rf_map[d - 1] == e->prev);
    if (__builtin_expect(s_rs_stat > 0, 0)) { s_rs_why[1]++; if (k) s_rs_why[k]++; else if (!(e->pad & RS_PLAIN)) s_rs_why[6]++; }
}
static int rs_config(void)
{
    static int on = -1;
    if (on < 0) {
        static const char* const dbg[] = { "CAP_EACH_VS", "DBG_VS_LOG", "DRAWARGS", "RT_REBIND", "VP_SUBMIT", "RT_CLEARDBG", "VP_TESTTRI", "BISECT" };
        const char* e = getenv("REC_SPLIT"); on = !(e && *e == '0'); const char* why = "REC_SPLIT";
        for (int i = 0; on && i < (int)(sizeof dbg / sizeof *dbg); i++) if (getenv(dbg[i])) { on = 0; why = dbg[i]; }
        e = getenv("REC_SPLIT_STAT"); s_rs_stat = e && *e == '1';
        e = getenv("REC_SPLIT_CHECK"); s_rt_mode = on && e ? atoi(e) : 0; s_rs_tr = s_rt_mode != 0; e = getenv("REC_SPLIT_FAULT"); s_rt_fault = e ? atoi(e) : 0;
        fprintf(stderr, "[REC_SPLIT] drawing commands written by %s%s%c", on ? "the render thread and the prep workers" : "the render thread alone: ", on ? "" : why, 10);
    }
    return on;
}
static __declspec(noinline) void rs_begin(const PrepJob* pj)   /* before the prepass */
{
    static int cap = -1; if (cap < 0) { const char* e = getenv("REC_SPLIT_CAP"); cap = e && *e == '1'; }   /* offline: pass pictures with the runs handed out */
    s_rs_active = rs_config() && pj && s_prep_nthr && !(g_lab_sw & 262144) && (!s_cp_active || cap) && s_d3d.vp_ready;
    s_rs_nrun = 0; s_rs_fl = 0; s_rs_a = s_rs_z = 0;
}
/* draws x..y stay with the render thread */
static void rs_keep(u32 x, u32 y)
{
    for (u32 i = 0; i < s_rs_nrun; i++) {
        RsRun* const r = &s_rs_run[i]; if (y < r->a || x >= r->b) continue;
        const u32 a = r->a, b = r->b;
        if (x > a) { r->b = x; if (y + 1u < b && s_rs_nrun < RS_MAX) { memmove(r + 2, r + 1, (s_rs_nrun - i - 1u) * sizeof *r); s_rs_nrun++; r[1].a = y + 1u; r[1].b = b; r[1].fl = r->fl; i++; } }
        else if (y + 1u < b) r->a = y + 1u;
        else r->b = r->a;
    }
}
#ifdef PS3RECOMP_DLSS
static __declspec(noinline) void pfx_keep(void)   /* the places of rsx_postfx.h stay in the main list */
{
    if (s_px_aoat != ~0u) rs_keep(s_px_aoat, s_px_aoat);
    if (s_px_aaat != ~0u) rs_keep(s_px_aaat - 1u, s_px_aaat);
}
#endif
static __declspec(noinline) void rs_plan(u32 last_scene, u32 composite, u32 fi, D3D12_CPU_DESCRIPTOR_HANDLE shared_dsv, u64 srv, u64 samp)
{
    s_rs_i = 0; s_rs_at = ~0u; s_rs_void = 0; s_rs_small = 0;
    if (!s_rs_active) return;
    s_rs_fi = fi; s_rs_dsv = shared_dsv; s_rs_srv = srv; s_rs_samp = samp;
    if (s_rs_fl & 0x80000000u) rs_close();
    if (s_turn_a != ~0u) { rs_keep(s_turn_a, s_turn_a + 1u); if (s_turn_b != ~0u) rs_keep(s_turn_b, s_turn_b); }
#ifdef PS3RECOMP_DLSS
    if (last_scene != ~0u) rs_keep(last_scene, last_scene);
    if (composite != ~0u) rs_keep(composite, composite);
    pfx_keep();   /* no condition here, see pfx_light */
    for (int k = 0; k < s_dlss_nov; k++) rs_keep(s_dlss_ov[k][0], s_dlss_ov[k][1]);
#endif
    u32 n = 0, parts = 0;
    for (u32 i = 0; i < s_rs_nrun; i++) { if (s_rs_run[i].b >= s_rf_count) s_rs_run[i].b = s_rf_count - 1u;   /* the frame's last draw is the loop's: rs_step always returns one */
        const u32 len = s_rs_run[i].b > s_rs_run[i].a ? s_rs_run[i].b - s_rs_run[i].a : 0; if (len <= RS_MIN) continue;
        const u32 p = (len - 1u + RS_PART - 1u) / RS_PART; if (parts + p > RS_MAX) break; parts += p; s_rs_run[n++] = s_rs_run[i]; }
    s_rs_nrun = n; if (n) s_rs_at = s_rs_run[0].a + 1u;
}
static int rs_lists(u32 job, u32 mainl)   /* the lists for one more part and for what follows it, made when first needed */
{
    ID3D12Device* const dv = s_d3d.device;
    if (!s_rs_main[0]) s_rs_main[0] = s_d3d.cmd_list;
    for (; !s_rs_main[mainl]; ) {
        if (FAILED(dv->lpVtbl->CreateCommandList(dv, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, s_d3d.cmd_allocators[(s_d3d.frame_index + 1u) % (u32)s_nbuf], NULL, &IID_ID3D12GraphicsCommandList, (void**)&s_rs_main[mainl]))) { s_rs_main[mainl] = NULL; return 0; }
        s_rs_main[mainl]->lpVtbl->Close(s_rs_main[mainl]); }
    RsJob* const j = &s_rsj[job];
    if (!j->cl) {
        for (int i = 0; i < FRAME_COUNT; i++) if (!j->al[i] && FAILED(dv->lpVtbl->CreateCommandAllocator(dv, D3D12_COMMAND_LIST_TYPE_DIRECT, &IID_ID3D12CommandAllocator, (void**)&j->al[i]))) { j->al[i] = NULL; return 0; }
        if (FAILED(dv->lpVtbl->CreateCommandList(dv, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, j->al[0], NULL, &IID_ID3D12GraphicsCommandList, (void**)&j->cl))) { j->cl = NULL; return 0; }
        j->cl->lpVtbl->Close(j->cl);
        if (dbt_supported()) j->cl->lpVtbl->QueryInterface(j->cl, &IID_ID3D12GraphicsCommandList1, (void**)&j->cl1);
    }
    return 1;
}
/* what every list needs before the first draw of the vertex program pass */
static void rs_setup(ID3D12GraphicsCommandList* c)
{
    c->lpVtbl->SetGraphicsRootSignature(c, s_d3d.vp_root_sig);
    ID3D12DescriptorHeap* heaps[] = { s_d3d.srv_heap, s_d3d.samp_heap };
    c->lpVtbl->SetDescriptorHeaps(c, s_d3d.samp_heap ? 2 : 1, heaps);
    c->lpVtbl->IASetPrimitiveTopology(c, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}
static __forceinline int rs_work(void)   /* one part, if there is one nobody has taken */
{
    const LONG n = s_rs_njob;
    for (LONG i = 0; i < n; i++) if (s_rsj[i].state == 1 && InterlockedCompareExchange(&s_rsj[i].state, 2, 1) == 1) { rs_job_run(&s_rsj[i]); _ReadWriteBarrier(); s_rsj[i].state = 3; return 1; }
    return 0;
}
/* The run's first draw is recorded, its targets are bound. Returns the first draw behind the run, 0 = the run stays with the render thread.
 * Afterwards nothing but the targets is bound. */
static u32 rs_hand(const RsRun* r, u32 fi, int rt, const int* m, int zs, D3D12_CPU_DESCRIPTOR_HANDLE shared_dsv, u64 srv, u64 samp)
{
    const D3D12DrawRecord* const f = &RFD(r->a);
    if (rt < 0 || rt >= MAX_OFF_RTS || f->rt_slot != rt || s_rs_cur + 1u >= RS_MAX + 2u) return 0;
    D3D12_CPU_DESCRIPTOR_HANDLE rh[4]; UINT nrt = 1; rh[0] = off_rt_rtv(rt);
    for (int i = 0; i < 3; i++) if ((f->rt_mrt[i] ? f->mrt_slot[i] : -1) != m[i]) return 0;
    for (int i = 0; i < 3 && m[i] >= 0; i++) rh[nrt++] = off_rt_rtv(m[i]);
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv = zs >= 0 ? zs_dsv(zs) : shared_dsv;
    const u32 from = r->a + 1u, n = r->b - from, p = (n + RS_PART - 1u) / RS_PART, k0 = (u32)s_rs_njob;
    if (k0 + p > RS_MAX) return 0;
    for (u32 i = 0; i < p; i++) if (!rs_lists(k0 + i, s_rs_cur + 1u)) { static int o; if (!o++) fprintf(stderr, "[REC_SPLIT] no room for another command list: the run stays with the render thread%c", 10); return 0; }
    if (__builtin_expect(s_rs_tr, 0) && !s_rt_old) return 0;             /* the check starts with the next list */
    gm_mark(GM_DRAW, from, f->fp_addr, 0, n);
    const HRESULT hc = s_rs_tr ? S_OK : s_d3d.cmd_list->lpVtbl->Close(s_d3d.cmd_list);
    if (FAILED(hc)) { static u32 o = 0; if (o++ < 10) fprintf(stderr, "[D3D12-CHECK] the runtime refused the command list before draw %u: 0x%08lX -> the graphics device will be lost%c", from, (unsigned long)hc, 10); }
    if (!s_rs_tr) s_rs_seq[s_rs_nseq++] = (ID3D12CommandList*)s_d3d.cmd_list;
    /* the guest's viewport against the target's size: the same for the whole run */
    const float tw = (float)s_d3d.off_rt[rt].w, th = (float)s_d3d.off_rt[rt].h; float vx = 1, vy = 1; int von = 0;
    if (f->rt_w && f->rt_h) { u32 pw = f->rt_w, ph = f->rt_h; particle_size(&pw, &ph);
        von = (pw != f->rt_w || ph != f->rt_h) && pw == (u32)tw && ph == (u32)th; vx = (float)pw / f->rt_w; vy = (float)ph / f->rt_h; }
    for (u32 i = 0; i < p; i++) {
        RsJob* const j = &s_rsj[k0 + i]; j->a = from + (u32)((u64)n * i / p); j->b = from + (u32)((u64)n * (i + 1u) / p); j->fi = fi; j->hr = S_OK;
        j->nrt = nrt; memcpy(j->rh, rh, sizeof rh); j->dsv = dsv; j->srv = srv; j->samp = samp; j->tw = tw; j->th = th; j->vx = vx; j->vy = vy; j->von = von;
        if (!s_rs_tr) s_rs_seq[s_rs_nseq++] = (ID3D12CommandList*)j->cl;
        if (__builtin_expect(s_rt_fault, 0) && !s_rs_tr) j->a++;         /* test: one draw of the part is lost */
        _ReadWriteBarrier(); j->state = 1; }
    _ReadWriteBarrier(); s_rs_njob = (LONG)(k0 + p);
    InterlockedIncrement(&s_prep_wake); if (p > 1u) WakeByAddressAll((PVOID)&s_prep_wake); else WakeByAddressSingle((PVOID)&s_prep_wake);
    s_rs_draws += n; s_rs_parts += p;
    if (__builtin_expect(s_rs_tr, 0)) return 0;                          /* the old path records the run as well, and only that one is submitted */
    /* the render thread's next list: the same allocator, the last list on it is closed */
    s_d3d.cmd_list = s_rs_main[++s_rs_cur];
    const HRESULT hr = s_d3d.cmd_list->lpVtbl->Reset(s_d3d.cmd_list, s_d3d.cmd_allocators[fi], NULL);
    if (FAILED(hr)) { static u32 o = 0; if (o++ < 10) fprintf(stderr, "[D3D12-CHECK] command list reset failed behind draw %u: 0x%08lX%c", r->b, (unsigned long)hr, 10); }
    cmd_state_reset(); rs_setup(s_d3d.cmd_list);
    s_d3d.cmd_list->lpVtbl->OMSetRenderTargets(s_d3d.cmd_list, nrt, rh, FALSE, &dsv);
    if (zs >= 0 && (r->fl & RS_DIRTY)) s_zs[zs].dirty = 1;
    return r->b;
}
/* record loop, top: the draw to go on with. s_rs_void and s_rs_small hold for this one draw */
static __declspec(noinline) u32 rs_step(u32 d, int rt, const int* m, int zs)
{
    if (__builtin_expect(s_rs_void != 0, 0)) { s_rs_void = 0; s_rs_small = 0; }
    if (__builtin_expect(d == s_rs_at, 0)) {
        const RsRun* const r = &s_rs_run[s_rs_i++]; s_rs_at = s_rs_i < s_rs_nrun ? s_rs_run[s_rs_i].a + 1u : ~0u;
        const u32 z = rs_hand(r, s_rs_fi, rt, m, zs, s_rs_dsv, s_rs_srv, s_rs_samp);
        if (z) { s_rs_void = ~0ull; s_rs_small = (r->fl & RS_SMALL) != 0; d = z; }
    }
    if (__builtin_expect(s_rs_tr, 0)) s_rs_trd = d;
    return d;
}
/* rsx_postfx.h: occlusion before the first light, edges behind the finished picture */
static __declspec(noinline) u32 pfx_step(u32 d, int rt, const int* m, int zs)
{
#ifdef PS3RECOMP_DLSS
    if (__builtin_expect(d == s_px_aoat || d == s_px_aaat, 0) && pfx_at(d, rt, m, zs)) s_rs_void = ~0ull;
#endif
    return d;
}
static __declspec(noinline) void rs_help(void) { while (rs_work()) InterlockedIncrement(&s_rs_by_rt); }   /* behind the record loop */
static __declspec(noinline) void rs_serve(void) { while (rs_work()) InterlockedIncrement(&s_rs_by_w); }   /* the prep workers */
static __declspec(noinline) void rs_list_ready(void) { if (__builtin_expect(s_rs_tr, 0)) rt_attach(s_d3d.cmd_list, 0, 0); }   /* cl_begin, the list reset */
static __declspec(noinline) void rs_list_begin(void)   /* cl_begin */
{
    if (s_rs_main[0]) s_d3d.cmd_list = s_rs_main[0]; s_rs_cur = 0; s_rs_nseq = 0;
    if (__builtin_expect(s_rt_mode == 2, 0)) { static u32 n; s_rs_tr = (++n >> 6) & 1; }   /* test: 64 lists compared, 64 really split, in turns */
}
/* cl_end, its own list closed: all lists of the frame in order */
static __declspec(noinline) u32 rs_collect(ID3D12CommandList** out)
{
    const LONG n = s_rs_njob;
    if (n) {
        rs_help(); const unsigned long long t0 = hz_tsc(); int it = 0;
        for (LONG i = 0; i < n; i++) { while (s_rsj[i].state != 3) { if (++it < 20000) YieldProcessor(); else SwitchToThread(); }
            if (FAILED(s_rsj[i].hr)) { static u32 o = 0; if (o++ < 10) fprintf(stderr, "[D3D12-CHECK] the runtime refused the list of draws %u..%u: 0x%08lX -> the graphics device will be lost%c", s_rsj[i].a, s_rsj[i].b, (unsigned long)s_rsj[i].hr, 10); }
            if (__builtin_expect(s_rs_tr, 0)) rt_compare(s_rsj[i].a, s_rsj[i].b);
            s_rsj[i].state = 0; }
        if (__builtin_expect(s_rs_tr, 0)) rt_report();
        s_rs_wait += hz_tsc() - t0; s_rs_njob = 0;
    }
    for (u32 i = 0; i < s_rs_nseq; i++) out[i] = s_rs_seq[i];
    out[s_rs_nseq] = (ID3D12CommandList*)s_d3d.cmd_list; const u32 all = s_rs_nseq + 1u; s_rs_nseq = 0;
    return all;
}
static __declspec(noinline) void rs_report(u32 draws)
{
    static u32 n; static unsigned long long c0; static LARGE_INTEGER q0; s_rs_all += draws;
    if (!ps3_telem_enabled() && s_rs_stat <= 0) return;
    if (!c0) { c0 = hz_tsc(); QueryPerformanceCounter(&q0); }
    const u32 every = s_rs_stat > 0 ? 20u : 600u; if (++n < every) return;
    LARGE_INTEGER q1, f; QueryPerformanceCounter(&q1); QueryPerformanceFrequency(&f); const double tpms = (double)(hz_tsc() - c0) / ((double)(q1.QuadPart - q0.QuadPart) * 1000.0 / (double)f.QuadPart);
    fprintf(stderr, "[REC_SPLIT] last %u frames: %llu of %llu draws a frame in %.1f parts; done by the workers %ld, by the render thread %ld; it waited %.3f ms a frame%c", n, (unsigned long long)(s_rs_draws / n),
            (unsigned long long)(s_rs_all / n), (double)s_rs_parts / n, InterlockedExchange(&s_rs_by_w, 0), InterlockedExchange(&s_rs_by_rt, 0), (double)s_rs_wait / tpms / n, 10);
    if (s_rs_stat > 0) { fprintf(stderr, "[REC_SPLIT] draws a frame: in the fast path %llu, window filled %llu; there kept because of a target read %llu, depth read %llu, shadow map %llu, no pipeline %llu; by their record %llu | by length of the run <32 %u, <64 %u, <128 %u, <256 %u, <512 %u, <1024 %u, <2048 %u, more %u%c",
            (unsigned long long)(s_rs_why[0] / n), (unsigned long long)(s_rs_why[1] / n), (unsigned long long)(s_rs_why[2] / n), (unsigned long long)(s_rs_why[3] / n), (unsigned long long)(s_rs_why[4] / n), (unsigned long long)(s_rs_why[5] / n), (unsigned long long)(s_rs_why[6] / n),
            s_rs_hist[0] / n, s_rs_hist[1] / n, s_rs_hist[2] / n, s_rs_hist[3] / n, s_rs_hist[4] / n, s_rs_hist[5] / n, s_rs_hist[6] / n, s_rs_hist[7] / n, 10); memset(s_rs_why, 0, sizeof s_rs_why); memset(s_rs_hist, 0, sizeof s_rs_hist); }
    n = 0; s_rs_draws = s_rs_all = s_rs_parts = s_rs_wait = 0;
}
