/* rsx_recrun.h (local, 2026-12-30): one part of a run of plain draws into its own command list (rsx_recsplit.h). Included by
 * rsx_d3d12_backend.c behind the lists of the still scenery. The same commands, in the same order, as the record loop of
 * render_frame_exec gives for such draws; bindings that are in force already are left out there and here.
 * Reads only: the records and everything a frame prepares before its record loop. */
static __attribute__((noinline)) void rs_job_run(RsJob* j)
{
    ID3D12GraphicsCommandList* const c = j->cl; const int par = s_rf_parity; const u32 frame = s_rf_frame_no;
    { const HRESULT ha = j->al[j->fi]->lpVtbl->Reset(j->al[j->fi]), hl = c->lpVtbl->Reset(c, j->al[j->fi], NULL); if (FAILED(ha) || FAILED(hl)) { j->hr = FAILED(ha) ? ha : hl; if (FAILED(hl)) return; } }
    if (__builtin_expect(s_rs_tr, 0)) rt_attach(c, 1, j->a);
    rs_setup(c); c->lpVtbl->OMSetRenderTargets(c, j->nrt, j->rh, FALSE, &j->dsv);
    ID3D12PipelineState* pso = NULL; D3D12_VIEWPORT cv; D3D12_RECT cr; int have_rect = 0; u32 vkey[6]; int have_vkey = 0;
    u64 srv = ~0ull, vcb = ~0ull, fcb = ~0ull; int samp = -1; u32 sref = 0xFFFFFFFFu;
    D3D12_VERTEX_BUFFER_VIEW vb; memset(&vb, 0, sizeof vb); ID3D12Resource* ir = NULL; u32 sdv = 0;   /* sdv: stride of the shadow lists' vertices while their buffers are bound */
    const u64 sd_v = s_sd_v.b.r ? s_sd_v.b.r->lpVtbl->GetGPUVirtualAddress(s_sd_v.b.r) : 0, sd_i = s_sd_i.b.r ? s_sd_i.b.r->lpVtbl->GetGPUVirtualAddress(s_sd_i.b.r) : 0, sd_m = s_sd_mat[par] ? s_sd_mat[par]->lpVtbl->GetGPUVirtualAddress(s_sd_mat[par]) : 0;
    const u64 pd_v = s_pd_v.b.r ? s_pd_v.b.r->lpVtbl->GetGPUVirtualAddress(s_pd_v.b.r) : 0, pd_i = s_pd_i.b.r ? s_pd_i.b.r->lpVtbl->GetGPUVirtualAddress(s_pd_i.b.r) : 0;
    u64 vcsz = 0; ID3D12Resource* const vcr = vc_resource(&vcsz); const u64 vcva = vcr ? vcr->lpVtbl->GetGPUVirtualAddress(vcr) : 0;
    for (u32 d = j->a; d < j->b; d++) {
        rf_pf(d);
        const D3D12DrawRecord* const dr = &RFD(d);
        if (dr->pso_memo != pso) { pso = dr->pso_memo; c->lpVtbl->SetPipelineState(c, pso); }
        if (__builtin_expect((dr->cull >> 24) & 1u, 0) && j->cl1) {   /* dbt_set */
            float mn = dr->dbmin, mx = dr->dbmax;
            if (!(mn >= 0.0f)) mn = 0.0f; if (mn > 1.0f) mn = 1.0f;
            if (!(mx >= 0.0f)) mx = 0.0f; if (mx > 1.0f) mx = 1.0f;
            if (mn > mx) { const float t = mn; mn = mx; mx = t; }
            j->cl1->lpVtbl->OMSetDepthBounds(j->cl1, mn, mx);
        }
        {   /* viewport and scissor: a function of six numbers of the record */
            u32 k[6] = { dr->vp_x, dr->vp_y, dr->vp_w, dr->vp_h, 0, 0 }; memcpy(&k[4], &dr->zmin, 4); memcpy(&k[5], &dr->zmax, 4);
            if (!have_vkey || memcmp(k, vkey, sizeof k)) {
                memcpy(vkey, k, sizeof k); have_vkey = 1;
                D3D12_VIEWPORT v = { 0, 0, j->tw, j->th, dr->zmin, dr->zmax };
                if (!(dr->zmax > 0.0f) && !(dr->zmin > 0.0f)) v.MaxDepth = 1.0f;
                if (dr->vp_w >= 2 && dr->vp_h >= 2 && (float)(dr->vp_x + dr->vp_w) <= j->tw + 0.5f && (float)(dr->vp_y + dr->vp_h) <= j->th + 0.5f) {
                    v.TopLeftX = (float)dr->vp_x; v.TopLeftY = (float)dr->vp_y; v.Width = (float)dr->vp_w; v.Height = (float)dr->vp_h;
                    if (j->von) { v.TopLeftX *= j->vx; v.TopLeftY *= j->vy; v.Width *= j->vx; v.Height *= j->vy; }
                }
                const D3D12_RECT s = { (LONG)v.TopLeftX, (LONG)v.TopLeftY, (LONG)(v.TopLeftX + v.Width), (LONG)(v.TopLeftY + v.Height) };
                if (!have_rect || memcmp(&cv, &v, sizeof v)) { c->lpVtbl->RSSetViewports(c, 1, &v); cv = v; }
                if (!have_rect || memcmp(&cr, &s, sizeof s)) { c->lpVtbl->RSSetScissorRects(c, 1, &s); cr = s; }
                have_rect = 1;
            }
        }
        {
            const u32 ss = (dr->srv_src_frame == frame && dr->srv_src <= d) ? dr->srv_src : d;
            const u64 h = j->srv + (u64)(s_dsrv_base + (u32)s_win_of[ss] * RSX_D3D_TEX_UNITS) * s_d3d.srv_inc;
            if (h != srv) { D3D12_GPU_DESCRIPTOR_HANDLE g; g.ptr = h; c->lpVtbl->SetGraphicsRootDescriptorTable(c, 1, g); srv = h; }
        }
        if (s_d3d.samp_heap) {
            int st = dr->samp_tbl; if (st < 0 || st >= s_samp_n) st = 0;
            if (st != samp) { D3D12_GPU_DESCRIPTOR_HANDLE g; g.ptr = j->samp + (u64)s_samp_off[st] * s_samp_inc; c->lpVtbl->SetGraphicsRootDescriptorTable(c, 3, g); samp = st; }
        }
        { const u64 va = vcb_gpu(par, dr->vcb_slot); if (va != vcb) { c->lpVtbl->SetGraphicsRootConstantBufferView(c, 0, va); vcb = va; } }
        if (s_d3d.vp_fpcb) { const u64 va = fcb_gpu(par, dr->fcb_slot); if (va != fcb) { c->lpVtbl->SetGraphicsRootConstantBufferView(c, 2, va); fcb = va; } }
        if (dr->sref != sref) { c->lpVtbl->OMSetStencilRef(c, dr->sref); sref = dr->sref; }
        if (dr->sd_stamp == frame) {   /* a shadow list: sd_exec */
            const u32 st = s_vl[dr->vlay].stride;
            if (st != sdv) {
                const D3D12_VERTEX_BUFFER_VIEW v[2] = { { sd_v, (UINT)s_sd_v.b.max, st }, { sd_m, s_sd_ring[par] * 64u, 64 } }; const D3D12_INDEX_BUFFER_VIEW ib = { sd_i, (UINT)s_sd_i.b.max, DXGI_FORMAT_R16_UINT };
                c->lpVtbl->IASetVertexBuffers(c, 0, 2, v); c->lpVtbl->IASetIndexBuffer(c, &ib); sdv = st; }
            c->lpVtbl->ExecuteIndirect(c, s_sd_sig, dr->sd_n, s_sd_arg[par], (u64)dr->sd_first * 20u, NULL, 0);
            ir = NULL; memset(&vb, 0, sizeof vb); continue;
        }
        sdv = 0;
        D3D12_VERTEX_BUFFER_VIEW v; memset(&v, 0, sizeof v);
        if (dr->pd_stamp == frame) {   /* a picture list's draw: pd_bind */
            v.BufferLocation = pd_v; v.SizeInBytes = (UINT)s_pd_v.b.max; v.StrideInBytes = VB_STRIDE_OF(dr);
            if (memcmp(&v, &vb, sizeof v)) { c->lpVtbl->IASetVertexBuffers(c, 0, 1, &v); vb = v; }
            if (ir != s_pd_i.b.r) { const D3D12_INDEX_BUFFER_VIEW b = { pd_i, (UINT)s_pd_i.b.max, DXGI_FORMAT_R16_UINT }; c->lpVtbl->IASetIndexBuffer(c, &b); ir = s_pd_i.b.r; }
            c->lpVtbl->DrawIndexedInstanced(c, dr->pd_n, 1, dr->pd_first, (INT)dr->pd_base, 0); continue;
        }
        if (dr->vb_chunk == VC_CHUNK_ID) {
            if (vcr) { v.BufferLocation = vcva; v.SizeInBytes = (UINT)vcsz; v.StrideInBytes = VB_STRIDE_OF(dr); if (memcmp(&v, &vb, sizeof v)) { c->lpVtbl->IASetVertexBuffers(c, 0, 1, &v); vb = v; } }
        } else {
            const u32 ck = dr->vb_chunk < VP_MAX_CHUNKS ? dr->vb_chunk : 0, st = VB_STRIDE_OF(dr);
            ID3D12Resource* const vc = (s_vbm_use[ck] && vbm_covered(ck, dr->vb_byte_offset, (u64)dr->vb_byte_offset + (u64)dr->vertex_count * st)) ? s_vbm_use[ck] : s_vpc_res[par][ck];
            if (vc && dr->vb_byte_offset < s_vp_max_verts * 256u) {
                v.BufferLocation = vc->lpVtbl->GetGPUVirtualAddress(vc) + dr->vb_byte_offset;
                v.SizeInBytes = (UINT)(vc == s_vbm_use[ck] ? s_vbm_usz[ck] : (u64)s_vp_max_verts * 256u) - dr->vb_byte_offset; v.StrideInBytes = st;
                if (memcmp(&v, &vb, sizeof v)) { c->lpVtbl->IASetVertexBuffers(c, 0, 1, &v); vb = v; } }
        }
        if (dr->ib_stamp == frame && dr->index_count && s_ib_res[par]) {
            D3D12_INDEX_BUFFER_VIEW ibv; UINT first = 0; ibv.Format = DXGI_FORMAT_R32_UINT;
            ID3D12Resource* const r = (s_ibm_use && vbm_covered(VP_MAX_CHUNKS, dr->ib_off, (u64)dr->ib_off + (u64)dr->index_count * 4u)) ? s_ibm_use : s_ib_res[par];
            if ((s_r11 & 8) && !(dr->ib_off & 3u)) { first = dr->ib_off >> 2;
                if (r != ir) { ibv.BufferLocation = r->lpVtbl->GetGPUVirtualAddress(r); ibv.SizeInBytes = r == s_ibm_use ? (UINT)s_vbm_usz[VP_MAX_CHUNKS] : VIB_BYTES; c->lpVtbl->IASetIndexBuffer(c, &ibv); ir = r; }
            } else { ibv.BufferLocation = r->lpVtbl->GetGPUVirtualAddress(r) + dr->ib_off; ibv.SizeInBytes = dr->index_count * 4u; c->lpVtbl->IASetIndexBuffer(c, &ibv); ir = NULL; }
            c->lpVtbl->DrawIndexedInstanced(c, dr->index_count, 1, first, 0, 0);
        } else c->lpVtbl->DrawInstanced(c, dr->vertex_count, 1, 0, 0);
    }
    { const HRESULT h = c->lpVtbl->Close(c); if (SUCCEEDED(j->hr)) j->hr = h; }
}
