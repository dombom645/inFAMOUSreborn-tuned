/* local (2026-12-30): the item loop of w6's command writer for the third time (items.h says what it does, items2.h how it
 * uses the lists of pd.h and sd.h).
 *
 * With the lists a draw takes less time than one access to main memory, and hints one or two draws ahead came too late:
 * more than half of the loop was waiting in four places (both tables of the lists, the draw's record, the list entry). So:
 *
 *   - what a draw needs from main memory is asked for E8_FAR draws ahead (e8_far), and what only the record or the table
 *     tells (the three blocks of a draw without an entry) E8_NEAR draws ahead (e8_near);
 *   - the triangles of a picture draw come from the table's slot, which is at hand, not from the 256 byte entry;
 *   - the registers of a material are worked out again only when their bytes changed (e8_pd_regs3);
 *   - shadow draws whose objects have no texture and no constant to set (four of five) take e8_sd_run: it reads the
 *     records where they are and brings the buffers in local store up to date once, at its end.
 *
 * The version before is off=prev3_e8de. */
#pragma once
static int s_e8_prev3 = -1;
static __attribute__((noinline, cold)) void e8_prev3_init(void) { s_e8_prev3 = spu_native_offmask("prev3_e8de") | spu_native_offmask("prev2_e8de") | spu_native_offmask("prev_e8de"); }
#define E8_PREV3() __builtin_expect((s_e8_prev3 < 0 ? e8_prev3_init() : (void)0, SPU_NATIVE_OFF_NOW(s_e8_prev3)), 0)
#define E8_FAR 8u
#define E8_NEAR 3u
D4_INL void e8_pf(const void* p) { _mm_prefetch((const char*)p, _MM_HINT_T0); }

/* draw `it` of the list comes E8_FAR draws from now */
D4_INL void e8_far(const uint8_t* it, const int sd, const int pd, uint32_t var, uint32_t osize, const int first)
{
    const uint32_t place = d4_r32(it + 4);
    e8_soon(place, 32);
    if (sd) e8_pf(&g_sd_slot[sd_home(place)]);
    if (pd) e8_pf(&g_pd_slot[pd_home(place | var)]);
    if (first || memcmp(it, it - 12, 4)) e8_soon(d4_r32(it), osize);
    if (first || memcmp(it + 8, it - 4, 4)) e8_pf(vm_base + d4_r32(it + 8));
}
/* E8_NEAR draws from now, its record is here: without an entry its three blocks are needed */
D4_INL void e8_near(const uint8_t* it, const e8_sd* sd, const e8_pd* pd)
{
    const uint32_t place = d4_r32(it + 4);
    if ((sd->on && e8_sd_entry(sd, place)) || (pd->on && pd->q_ok && e8_pd_entry(pd, place))) return;
    if (__builtin_expect(place >= 0xC0000000u || !e8_mapped(place) || !e8_mapped(place + 31), 0)) return;
    const uint8_t* const d = vm_base + place;
    e8_soon(d4_r32(d + 4) & ~15u, 112); e8_soon(d4_r32(d + 8), 48); e8_soon(d4_r32(d + 12), 64);
}

/* e8_pd_regs, when the 88 bytes it reads changed */
typedef struct { __m256i a, b; __m128i c; uint64_t d; } e8_q88;
D4_INL int e8_q88_same(e8_q88* w, const uint8_t* q)
{
    const __m256i a = _mm256_loadu_si256((const __m256i*)q), b = _mm256_loadu_si256((const __m256i*)(q + 32));
    const __m128i c = _mm_loadu_si128((const __m128i*)(q + 64)); uint64_t d; memcpy(&d, q + 80, 8);
    const __m256i x = _mm256_or_si256(_mm256_xor_si256(a, w->a), _mm256_xor_si256(b, w->b)); const __m128i y = _mm_xor_si128(c, w->c);
    if (_mm256_testz_si256(x, x) && _mm_testz_si128(y, y) && d == w->d) return 1;
    w->a = a; w->b = b; w->c = c; w->d = d; return 0;
}

/* ---- shadow draws, the short way ----
 * From the draw at `cur` on, as long as each has an entry; returns how many it took. The caller then brings the buffers up
 * to date. The draws of this kind need of their record the first byte, of the tile the first byte, and no object. */
static __attribute__((noinline)) uint32_t e8_sd_run(spu_context* ctx, e8_sd* s, u128 vsp, u128 vB, uint32_t G, uint32_t C, const uint32_t cur, const uint32_t m)
{
    uint8_t* const ls = ctx->ls; const uint32_t B = vB._u32[0]; const uint8_t* const a0 = ls + cur; const uint8_t* const vm = vm_base;
    const uint8_t pull = ls[G + 1152 + 0x17] & 32; const uint32_t q7 = s->q7, q13 = s->q13;
    uint32_t P = d4_r32(ls + B + 8), E = d4_r32(ls + B + 4), n = s->n, last = s->last, room = s->room, draws = 0, tris = 0, k = 0, tile_ea = 0; int hidden = -1;
    PS3_LAB_POINT();
    if (P != s->end) s->end = 0;
    int open = s->end && e8_list_open(ls + s->head, (SD_HEAD_WORDS + n) << 18 | 0x40000100u, SD_LIST | n);
#define E8_RUN_SYNC() do { if (draws) { if (open) { e8_w32(ls + s->head, (SD_HEAD_WORDS + n) << 18 | 0x40000100u); e8_w32(ls + s->head + 4, SD_LIST | n); e8_w32(ls + s->head + 4 + SD_ROOM_AT, SD_ROOM | room); e8_w32(ls + B + 8, P); s->n = n; s->room = room; s->end = P; } \
        e8_w32(ls + C + 8, d4_r32(ls + C + 8) + draws); e8_w32(ls + C + 20, d4_r32(ls + C + 20) + tris); draws = tris = 0; } s->last = last; } while (0)
    for (; k < m; k++) {
        const uint8_t* const it = a0 + 12 * k;
        if (k + E8_FAR < m) {
            const uint8_t* const f = it + 12 * E8_FAR; const uint32_t p = d4_r32(f + 4);
            e8_pf(vm + p); e8_pf(&g_sd_slot[sd_home(p)]);
            if (memcmp(f + 8, f - 4, 4)) e8_pf(vm + d4_r32(f + 8));
        }
        const uint32_t place = d4_r32(it + 4), te = d4_r32(it + 8);
        if (!SD_IN_AREA(place) || (place & 15) || !e8_mapped(place)) break;
        const SdSlot* const t = sd_find(place);
        if (!t) break;
        const uint32_t i = __atomic_load_n(&t->idx, __ATOMIC_ACQUIRE);
        if (i - 1u >= SD_ENTS - 1u || t->q7 != q7 || t->q13 != q13) break;
        const uint8_t d0 = vm[place];
        if (d0 & 24) break;
        if (te != tile_ea || hidden < 0) { if (te >= 0xC0000000u || (te & 15) || !e8_mapped(te)) break; tile_ea = te; hidden = vm[te] != 0; }
        if ((d0 & 64) || hidden) continue;
        uint32_t v = i | ((pull & d0) ? SD_PULL : 0);
        if ((v ^ last) & SD_PULL) v = e8_sd_same(last, v);
        last = v;
        if (__builtin_expect(!open || P + 4 > E || n >= SD_LIST_MAX, 0)) {   /* a new list, as e8_sd_put opens it */
            E8_RUN_SYNC();
            if (P + 8 + 4 * SD_HEAD_WORDS > E) {
                e8_out out = { ctx, vB, spu_ai(vsp, -352), 400, { 0, 0, B } };
                e8_load(&out);
                if (!e8_more(&out, 256, 0xBD98)) { open = 0; s->end = 0; P = d4_r32(ls + B + 8); E = d4_r32(ls + B + 4); continue; }   /* no room: as a draw whose block is left out */
                e8_sync(&out);
            }
            if (!e8_sd_open(ctx, s, vsp, vB, G)) { open = 0; P = d4_r32(ls + B + 8); E = d4_r32(ls + B + 4); continue; }
            P = s->end; n = 0; room = 0; open = 1; E = d4_r32(ls + B + 4);
        }
        e8_w32(ls + P, v); P += 4; n++; draws++; tris += t->tri; room += sd_runs(t->tri);
    }
    E8_RUN_SYNC();
#undef E8_RUN_SYNC
    return k;
}

static uint32_t nat_hand3_e8de_loop(spu_context* ctx, int step)
{
    if (E8_PREV3()) return e8_loop2(ctx, step);
    if (!SPU_LOOP_ENTRY_OK(ctx)) return 0xFBA8;
    const u128 vsp = ctx->gpr[1], vG = ctx->gpr[84], vR = ctx->gpr[87], v101 = ctx->gpr[101], vB = ctx->gpr[102], v105 = ctx->gpr[105];
    const uint32_t sp = vsp._u32[0], G = vG._u32[0], R = vR._u32[0];
    uint32_t cur = ctx->gpr[83]._u32[0], next = ctx->gpr[90]._u32[0], list = ctx->gpr[91]._u32[0];
    uint32_t rec = ctx->gpr[86]._u32[0] >> 5, rec1 = ctx->gpr[88]._u32[0];          /* this item's record buffer, the next one's */
    uint32_t obj = ctx->gpr[89]._u32[0], obj1 = ctx->gpr[94]._u32[0], tile = ctx->gpr[93]._u32[0], tile1 = ctx->gpr[92]._u32[0];
    const uint32_t n = ctx->gpr[95]._u32[0]; uint32_t i = ctx->gpr[96]._u32[0];
    if (__builtin_expect(((sp | G | R) & 15) != 0 || ((cur | next | list) & 3) != 0 || (sp | G | R | cur | next | list) > 0x3FFFF ||
                         (rec | rec1 | tile | tile1) > 1 || (obj | obj1) > 3 || R > 0x3A000 || !e8_hand(), 0)) return nat_e8de_loop(ctx, step);
    if (__builtin_expect(step != 0, 0)) return e8_loop2(ctx, step);
    const int fast = e8_dma_ok(ctx, R), direct = e8_direct_ok();
    /* the plain shape: fast copies, a list that lies in one piece */
    if (__builtin_expect(fast != 3 || !direct || next != list || cur + 12 != list || (int32_t)i < 0 || (int32_t)n < (int32_t)i || n - i > 4096 || cur + 12 * (n - i + 1) > SPU_LS_SIZE || s_sd_test > 0, 0)) return e8_loop2(ctx, step);
    s_spu_loop_abi = 1;
    u128 v99 = ctx->gpr[99], v100 = ctx->gpr[100];   /* the object last written, and its address in main memory */
    const __m128 row3 = d4_finq(_mm_loadu_si128((const __m128i*)&ctx->gpr[103]));   /* 0 0 0 1 */
    if (!s_h8_ready) h8_init();
    ctx->int_enable = 1;
    uint32_t pc;
    e8_sd sd; e8_sd_start(&sd, ctx->ls, G, 0, fast, direct);
    if (__builtin_expect(s_sd_test > 0, 0)) return e8_loop2(ctx, step);   /* e8_sd_start may have turned a test on */
    const int more = (int32_t)d4_r32(ctx->ls + G + 1128) > 0, hand = more && e8_more_ok(ctx->ls, G);
    e8_pd pd; e8_pd_start(&pd, ctx->ls, G, 0, fast, direct);
    const uint32_t osize = (d4_r32(ctx->ls + G + 1124) + 15) & ~15u, ofar = osize > 512 ? 512 : osize;
    const int plain = d4_r32(ctx->ls + G + 860) == 0 && d4_r32(ctx->ls + G + 780 + 312) == 0;   /* 0x5348 and 0x8140 have nothing to do */
    const int run = sd.on && plain && ctx->ls[G + 776] == 0;
    e8_q88 was; memset(&was, 0, sizeof was); if (pd.on) e8_q88_same(&was, ctx->ls + G + 1152);
    const uint32_t end = cur + 12 * (n - i + 1);       /* behind the last item of the list */
    for (uint32_t a = cur; a < cur + 12 * E8_FAR && a < end; a += 12) {
        if (run) { const uint32_t p = d4_r32(ctx->ls + a + 4); e8_pf(vm_base + p); e8_pf(&g_sd_slot[sd_home(p)]); e8_pf(vm_base + d4_r32(ctx->ls + a + 8)); }
        else e8_far(ctx->ls + a, sd.on, pd.on, pd.var, ofar, a == cur);
    }
    int tried = 0;
    for (;;) {
        uint8_t* ls = ctx->ls; uint8_t* const spu_rc_ls = ls;
        if (run && sd.q_ok && !tried) {
            const uint32_t m = n - i + 1, k = e8_sd_run(ctx, &sd, vsp, vB, G, v101._u32[0], cur, m);
            tried = 1;                                       /* the draw it stopped at goes the long way */
            if (k) {
                /* As if every draw had gone through the loop. At the top of the draw j of the list its record is in the buffer
                 * rec ^ (j & 1), the one after in the other; an object or tile that changes gets the next buffer when its
                 * draw is fetched, two draws ahead. First which buffers got what (oa, ta: the list place last put there): */
                const uint32_t cn = cur + 12 * k; const int done = k == m;   /* cn: the draw at hand now */
                uint32_t oa[3] = { 0, 0, 0 }, ta[2] = { 0, 0 }, op = obj;
                int moved = d4_r32(ls + cur) != v100._u32[0];                /* did the object change on the way? */
                for (uint32_t z = cur; z != cn; z += 12) {
                    op = obj; obj = obj1; tile = tile1;
                    if (z != cur && memcmp(ls + z, ls + z - 12, 4)) moved = 1;
                    if (z + 24 < end) {
                        const uint8_t* const f = ls + z + 24;
                        if (memcmp(f, f - 12, 4)) { obj1 = (obj + 1) % 3; oa[obj1] = z + 24; }
                        if (memcmp(f + 8, f - 4, 4)) { tile1 = 1 - tile; ta[tile1] = z + 24; }
                    }
                }
                if (moved) { spu_ls_write128(ctx, sp + 16, spu_link(0xFEF8)); v100 = e8_v(d4_r32(ls + cn - 12)); v99 = e8_v(R + 21888 + 512 * op); }
                rec ^= (done ? k - 1 : k) & 1; rec1 = 1 - rec;
                const uint32_t here = done ? cn - 12 : cn, other = cn + 12 < end && !done ? cn + 12 : here - 12;   /* what the two record buffers hold */
                const uint32_t tag0 = d4_r32(ls + sp + 432 + 4 * rec), tag1 = d4_r32(ls + sp + 432 + 4 * rec1);
                for (int z = 0; z < 3; z++) if (oa[z]) e8_get2(ctx, 0, fast, tag0, R + 21888 + 512 * z, d4_r32(ls + oa[z]), osize);
                for (int z = 0; z < 2; z++) if (ta[z]) e8_get2(ctx, 0, fast, tag0, R + 23424 + 32 * z, d4_r32(ls + ta[z] + 8), 32);
                e8_get2(ctx, 0, fast, tag0, R + 21760 + 32 * rec, d4_r32(ls + here + 4), 32);
                if (other >= cur) e8_get2(ctx, 0, fast, tag1, R + 21760 + 32 * rec1, d4_r32(ls + other + 4), 32);
                pd.last = 0; ctx->steps += 8 * k; list += 12 * k; cur = cn;
                if (done) { next = rec1; i = 0xFFFFFFFFu; pc = 0x101DC; break; }
                next = list; i += k;
                if (SPU_LOOP_HOP_STOP(ctx)) { pc = 0xFBA8; break; }
            }
        }
        uint32_t tag = d4_r32(ls + sp + 432 + 4 * rec);
        e8_wait2(ctx, 0, fast, tag);
        const uint32_t D = R + 21760 + 32 * rec;
        PS3_LAB_POINT();   /* LIVE_AB: the transfers below leave it out */
        if (ls[G + 776] == 0 || d4_r32(ls + D) << 24 >> 29 == d4_r32(ls + G + 1412)) {
            const uint32_t O = R + 21888 + 512 * obj, T = R + 23424 + 32 * tile;
            const u128 vD = e8_v(D), vO = e8_v(O), vT = e8_v(T);
            const uint32_t place = d4_r32(ls + cur + 4);
            uint32_t ent = sd.on && !(ls[D] & 24) ? e8_sd_entry(&sd, place) : 0;
            if (!ent && !pd.on) {   /* pd: only once the material is known, below */
            e8_get2(ctx, 0, fast, tag, 0x12840, d4_r32(ls + D + 4) & ~15u, 112);
            e8_get2(ctx, 0, fast, tag, 0x12810, d4_r32(ls + D + 8), 48);
            e8_get2(ctx, 0, fast, tag, 0x127D0, d4_r32(ls + D + 12), 64);
            }
            uint32_t fresh = 0;
            if (d4_r32(ls + cur) != v100._u32[0]) {
                if (!plain) {
                ctx->gpr[3] = vG; ctx->gpr[4] = vO; ctx->gpr[5] = v99; ctx->gpr[6] = vB;
                E8_DRAW(1, nat_hand_e8de_5348, jobmod_e8de8458194f_eDF40_rc_spu_func_00005348, 0x5348, 0xFECC, vsp, 4);
                ctx->gpr[3] = spu_ai(vG, 780); ctx->gpr[4] = vG; ctx->gpr[5] = vO; ctx->gpr[6] = v99; ctx->gpr[7] = vB;
                E8_DRAW(1, nat_hand_e8de_8140, jobmod_e8de8458194f_eDF40_rc_spu_func_00008140, 0x8140, 0xFEF8, vsp, 5);
                ls = ctx->ls;
                fresh = (ctx->gpr[3]._u32[0] & 255) != 0;
                } else spu_ls_write128(ctx, sp + 16, spu_link(0xFEF8));   /* what the second call leaves behind: its return address */
                if (ls[G + 776] == 0) { v100 = e8_v(d4_r32(ls + cur)); v99 = vO; }
                if (sd.on) e8_sd_regs(&sd, ls, G);
                if (pd.on && !e8_q88_same(&was, ls + G + 1152)) e8_pd_regs(&pd, ls, G);
            }
            uint32_t pen = 0, ask = 0;
            if (pd.on) {
                const int may = pd.q_ok && !(sd.on && sd.q_ok) && SD_IN_AREA(place) && !(ls[D] & 24), seen = !((ls[D] & 64) || ls[T]);
                uint32_t tri = 0;
                pen = may ? e8_pd_entry3(&pd, place, &tri) : 0;
                if (!ent && !pen) {
                    e8_get2(ctx, 0, fast, tag, 0x12840, d4_r32(ls + D + 4) & ~15u, 112);
                    e8_get2(ctx, 0, fast, tag, 0x12810, d4_r32(ls + D + 8), 48);
                    e8_get2(ctx, 0, fast, tag, 0x127D0, d4_r32(ls + D + 12), 64);
                }
                if (pen) {
                    if (more) { (hand ? e8_more3 : e8_item_more)(ctx, vG, vO, D, vT, vR, vB, vsp); ls = ctx->ls; }
                    if (seen) e8_pd_put3(ctx, &pd, vsp, vB, G, D, R, v101._u32[0], pen, tri);
                    sd.end = 0; if (seen) sd.last = 0;
                    goto drawn;
                }
                ask = may && seen && !pen; pd.last = 0;
            }
            if (sd.on) {
                if (d4_r32(ls + vB._u32[0] + 8) != sd.end) sd.end = 0;   /* the material wrote something: the list is closed */
                const int may = sd.q_ok && SD_IN_AREA(place) && !(ls[D] & 24), seen = !((ls[D] & 64) || ls[T]);
                const uint32_t had = ent;
                ent = may ? e8_sd_entry(&sd, place) : 0;
                if (ent) {
                    if (seen) e8_sd_put(ctx, &sd, vsp, vB, G, D, v101._u32[0], ent, sd_find(place)->tri);
                    goto drawn;
                }
                if (had) {   /* another vertex program came with the object, or the entry just went: the normal way after all */
                    e8_get2(ctx, 0, fast, tag, 0x12840, d4_r32(ls + D + 4) & ~15u, 112);
                    e8_get2(ctx, 0, fast, tag, 0x12810, d4_r32(ls + D + 8), 48);
                    e8_get2(ctx, 0, fast, tag, 0x127D0, d4_r32(ls + D + 12), 64);
                }
                if (may && seen && !ent) { e8_sd_hint(ctx, &sd, vsp, vB, place, d4_r16(ls + 0x12844)); ls = ctx->ls; }
                sd.end = 0; if (seen) sd.last = 0;
            }
            if (more) (hand ? e8_more3 : e8_item_more)(ctx, vG, vO, D, vT, vR, vB, vsp);
            e8_wait2(ctx, 0, fast, tag);
            ls = ctx->ls;
            {   /* the object's 3 x 4 matrix (rows) after the view's, moved to the eye */
                __m128 c[4] = { e8_fq(ls + 0x12810), e8_fq(ls + 0x12820), e8_fq(ls + 0x12830), row3 }, v[4], o[4];
                _MM_TRANSPOSE4_PS(c[0], c[1], c[2], c[3]);
                for (int k = 0; k < 4; k++) v[k] = e8_fq(ls + 0x127D0 + k * 16);
                for (int k = 0; k < 4; k++) o[k] = e8_mix3(v, c[k]);
                const __m128 p = d4_finq(d4_rq(ls + 0x12868));
                const __m128 at = _mm_fmadd_ps(o[2], e8_sp(p, 2), _mm_fmadd_ps(o[1], e8_sp(p, 1), _mm_mul_ps(o[0], e8_sp(p, 0))));
                const __m128 w = _mm_sub_ps(_mm_add_ps(_mm_add_ps(o[3], v[3]), at), e8_fq(ls + G + 0xB0));
                uint8_t* mt = ls + sp + 0x240;
                for (int k = 0; k < 3; k++) d4_wq(mt + k * 16, _mm_castps_si128(o[k]));
                d4_wq(mt + 48, _mm_castps_si128(e8_xyz(w, 1.0f)));
            }
            ctx->gpr[3] = vG; ctx->gpr[4] = spu_ai(spu_ai(vsp, 32), 544); ctx->gpr[5] = spu_ila(0x12840); ctx->gpr[6] = vD; ctx->gpr[7] = vT;
            ctx->gpr[8] = vB; ctx->gpr[9] = vR;
            if (ls[G + 772] != 0) {
                ctx->gpr[10] = v105; ctx->gpr[11] = v101;
                E8_DRAW(1, nat_hand2_e8de_B2C8, jobmod_e8de8458194f_eDF40_rc_spu_func_0000B2C8, 0xB2C8, 0x1034C, vsp, 8);
            } else if (ls[G + 773] == 0) {
                ctx->gpr[10] = v105; ctx->gpr[11] = v101;
                E8_DRAW(1, nat_hand2_e8de_9838, jobmod_e8de8458194f_eDF40_rc_spu_func_00009838, 0x9838, 0x10314, vsp, 8);
            } else {
                const int done = (!E8_PREV4() && e8_light(ctx, vsp, vG, vB, sp + 0x240, 0x12840, D, vT._u32[0], R, fresh, v105._u32[0], v101._u32[0]));
                if (!done) {   /* e8_light may have used the registers */
                    ctx->gpr[3] = vG; ctx->gpr[4] = spu_ai(spu_ai(vsp, 32), 544); ctx->gpr[5] = spu_ila(0x12840); ctx->gpr[6] = vD; ctx->gpr[7] = vT; ctx->gpr[8] = vB; ctx->gpr[9] = vR;
                    ctx->gpr[10] = e8_v(fresh); ctx->gpr[11] = v105; ctx->gpr[12] = v101;
                    e8_call(ctx, jobmod_e8de8458194f_eDF40_rc_spu_func_0000C2F8, 0xC2F8, 0x101B4, vsp, 8);
                }
            }
            if (__builtin_expect(ask, 0)) e8_pd_hint(ctx, &pd, vsp, vB, place, d4_r16(ctx->ls + 0x12844));
            drawn: ls = ctx->ls;
        }
        ctx->steps += 8; tried = 0;
        /* the next item */
        cur = next; list += 12; obj = obj1; tile = tile1;
        if (i == n) { next = rec1; i = 0xFFFFFFFFu; pc = 0x101DC; break; }
        i++;
        rec = rec1; rec1 = 1 - rec; next = list;
        if ((int32_t)n > (int32_t)i) {   /* start on the one after */
            tag = d4_r32(ls + sp + 432 + 4 * rec1);
            e8_get2(ctx, 0, fast, tag, R + 21760 + 32 * rec1, d4_r32(ls + list + 4), 32);
            if (!run) {
                if (cur + 12 * E8_FAR < end) e8_far(ls + cur + 12 * E8_FAR, sd.on, pd.on, pd.var, ofar, 0);
                if (cur + 12 * E8_NEAR < end) e8_near(ls + cur + 12 * E8_NEAR, &sd, &pd);
            }
            if (d4_r32(ls + list) != d4_r32(ls + cur)) {
                obj1 = (obj + 1) % 3;
                e8_get2(ctx, 0, fast, tag, R + 21888 + 512 * obj1, d4_r32(ls + list), osize);
            }
            if (d4_r32(ls + list + 8) != d4_r32(ls + cur + 8)) {
                tile1 = 1 - tile;
                e8_get2(ctx, 0, fast, tag, R + 23424 + 32 * tile1, d4_r32(ls + list + 8), 32);
            }
        }
        if (SPU_LOOP_HOP_STOP(ctx)) { pc = 0xFBA8; break; }
    }
    ctx->gpr[1] = vsp;
    ctx->gpr[83] = e8_v(cur); ctx->gpr[90] = e8_v(next); ctx->gpr[91] = e8_v(list);
    ctx->gpr[85] = e8_v(rec << 2); ctx->gpr[86] = e8_v(rec << 5); ctx->gpr[88] = e8_v(rec1);
    ctx->gpr[89] = e8_v(obj); ctx->gpr[94] = e8_v(obj1); ctx->gpr[93] = e8_v(tile); ctx->gpr[92] = e8_v(tile1);
    ctx->gpr[96] = e8_v(i); ctx->gpr[99] = v99; ctx->gpr[100] = v100;
    return pc;
}
