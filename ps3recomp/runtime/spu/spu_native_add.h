/* spu_native_add.h -- local: the job programs' shared "add to a word in game memory" (cellAtomicAdd32 as the jobs were linked with it),
 * the same 40 instructions in eight of them (8be4, e8de, 50f3, d466, 153e, 885c, c83d, d3e3). Included by their native.h:
 *     #include "spu_native_add.h"
 *     SPU_NATIVE_ADD(nat_8be4_add, 0x6958)        and        ATOMIC 0x00006958 nat_8be4_add 0
 *
 * r3 = address of the word, r4 = what to add; returns the word as it was in r3 (the rest of its quadword behind it). The line goes
 * through LS 0x80. The original reads the line with a reservation, adds, writes it back if the reservation still holds, and starts
 * over if not. Five workers taking their next piece from one counter spent most tries on that (tower 2026-12-30: 8be4 got 43% of its
 * writes refused). Here the read, the add and the write happen under one hold of the line's lock (spu_ll_rmw), so no try is lost.
 * The interrupt enable is off inside and on afterwards, whatever it was: like the original's bid / bie. LIVE_AB sw:65536 = original. */
#ifndef SPU_NATIVE_ADD_H
#define SPU_NATIVE_ADD_H
#include "spu_native.h"
extern volatile int g_lab_sw;
typedef struct { u128 r6, r7, r13, r16, r17, r18; uint32_t st, put_st; } spu_add_regs;
static int spu_add_body(spu_context* ctx, void* a)
{
    spu_add_regs* const x = (spu_add_regs*)a; uint8_t* spu_rc_ls = ctx->ls; const uint32_t at = spu__p32(x->r6);
    x->st = ctx->atomic_stat;
    x->r16 = spu_ls_read128(ctx, at); x->r18 = spu_cwd(x->r6, 0);
    x->r7 = spu_rotqby(x->r16, x->r6); x->r17 = spu_a(x->r7, x->r13);
    spu_ls_write128(ctx, at, spu_shufb(x->r17, x->r16, x->r18));
    return 1;
}
static inline __attribute__((always_inline)) int spu_add_run(spu_context* ctx, int dry, uint32_t self)
{
    if (__builtin_expect(g_lab_sw & 65536, 0)) return 0;
    const int ie = ctx->int_enable; ctx->int_enable = 0;                       /* it does not matter here, but the gate asks */
    const u128 r3 = ctx->gpr[3], line = spu_andi(r3, -128); const uint32_t ea = spu__p32(line);
    if (!spu_ll_gate(ctx) || (!dry && !spu_ll_line_ok(ea))) { ctx->int_enable = ie; return 0; }
    spu_add_regs x; x.put_st = 0; x.r13 = ctx->gpr[4]; x.r6 = spu_ai(spu_andi(r3, 124), 128);
    ctx->mfc_lsa = 128; ctx->mfc_eal = ea;
    if (spu_ll_rmw(ctx, ea, 0x80, dry, spu_add_body, &x, &x.put_st)) { ctx->int_enable = 1; return 1; }   /* dry run off the record: noted there */
    ctx->gpr[2] = spu_ai(spu_link(self + 0x90u), 8); ctx->gpr[3] = x.r7; ctx->gpr[4] = spu_il(208); ctx->gpr[5] = spu_il(128);
    ctx->gpr[6] = x.r6; ctx->gpr[7] = x.r7; ctx->gpr[8] = line; ctx->gpr[9] = spu_il(128); ctx->gpr[10] = spu_il(180); ctx->gpr[11] = spu_il(208);
    ctx->gpr[12] = line; ctx->gpr[13] = x.r13; ctx->gpr[14] = spu_make_preferred_u32(x.put_st); ctx->gpr[15] = line;
    ctx->gpr[16] = x.r16; ctx->gpr[17] = x.r17; ctx->gpr[18] = x.r18;
    ctx->int_enable = 1;
    return 1;
}
#define SPU_NATIVE_ADD(NAME, SELF) static int NAME(spu_context* ctx, int dry) { return spu_add_run(ctx, dry, (SELF)); }
#endif
