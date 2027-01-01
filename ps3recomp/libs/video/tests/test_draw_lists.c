/* Lists of draws sent to method 0x100 (ps3emu/ps3_statdraw.h) on the word-by-word path: whole ones are drawn, damaged ones and old ones in
 * skipped memory are left out. Built with rsx_commands.c. Argument = the case, 0 to 5 */
#include "rsx_commands.h"
#include "ps3emu/ps3_statdraw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
SdEnt g_sd_ent[SD_ENTS]; PdEnt g_pd_ent[PD_ENTS]; uint8_t* vm_base; static u32 pd, sd, sink;
void rsx_pd_count_old(u32 n) { pd += n; } void rsx_sd_count_old(u32 n) { sd += n; }
void rsx_sd_packet(u32 n);
static uint32_t rows(const PdHead* h, const PdEnt* e, const uint8_t* it, uint16_t* reg, uint16_t* n, float (*o)[4])
{   /* reads the parts e8_pd_rows reads */
    uint32_t nb = 0; (void)e; (void)it; memset(o, 0, 24 * 16);
    for (int i = 0; i < PDR_N; i++) { const uint16_t r = (uint16_t)(h->base[2 * i] << 8 | h->base[2 * i + 1]); if (r == 0xFFFF) continue;
        if (i == PDR_MVP) sink += h->proj[63]; if (i == PDR_EYE) sink += h->eye2[15]; if (i == PDR_LIGHT) sink += h->light[51]; reg[nb] = r; n[nb++] = k_pd_rows[i]; }
    return nb;
}
uint32_t (*volatile g_pd_rows)(const PdHead*, const PdEnt*, const uint8_t*, uint16_t*, uint16_t*, float (*)[4]) = rows;
static u32 w[2048]; static rsx_state st;
static void half(u32 at, u32 v) { u32* p = &w[1 + at / 4]; *p = at & 2 ? (*p & 0xFFFF0000u) | v : (*p & 0xFFFFu) | v << 16; }
static u32 mk(u32 f, u32 n, u32 room)
{
    memset(w, 0, sizeof w); w[0] = PD_LIST | n; for (u32 i = 0; i < PDR_N; i++) half(2 * i, 0xFFFF);
    if (f & PDF_PROJ) half(2, 256); if (f & PDF_LIGHT) half(2 * PDR_LIGHT, 270); if (f & PDF_EYE2) half(2 * PDR_EYE, 280);
    half(PDH_FLAGS, f | room << PD_ROOM_SH); w[1 + PDH_Q / 4] = 1u << 24; const u32 h = pd_head_words(f), it = f & PDF_ONE ? 1 : 5; for (u32 k = 0; k < n; k++) w[h + k * it] = 1 + k; return h + n * it;
}
static void put(u32 d) { rsx_process_method(&st, 0x100, d); }
static void all(u32 len, u32 n) { rsx_sd_packet(len); for (u32 i = 0; i < n; i++) put(w[i]); }
static int want(const char* s, u32 p, u32 q) { const int ok = pd == p && sd == q; printf("%s  %-62s %u + %u draws\n", ok ? "ok  " : "BAD ", s, pd, sd); pd = sd = 0; return !ok; }
int main(int c, char** v)
{
    const int k = c > 1 ? atoi(v[1]) : 0; int bad = 0; u32 n; rsx_state_init(&st); setvbuf(stdout, 0, _IONBF, 0);
    switch (k) {
    case 0: for (u32 f = 0; f < 16; f++) for (u32 room = 0; room < 4096; room += 455) { if ((f & 1) && (f & 8)) continue; n = mk(f, 7, room); all(n, n); if (pd != 7) bad++; pd = 0; }
            printf("%s  whole lists of every kind, with any room number: %d wrong\n", bad ? "BAD " : "ok  ", bad);
            n = mk(PDF_PROJ, PD_LIST_MAX, 9); all(n, n); bad += want("the longest picture list", PD_LIST_MAX, 0);
            memset(w, 0, sizeof w); w[0] = SD_LIST | 1024; for (u32 i = 0; i < 1024; i++) w[21 + i] = 1 + i; all(1045, 1045); bad += want("the longest shadow list", 0, 1024); break;
    case 1: n = mk(PDF_PROJ, 3, 4); rsx_sd_packet(200); for (u32 i = 0; i < 40; i++) put(0x3F800000u + i); for (u32 i = 0; i < n; i++) put(w[i]); for (u32 i = 40 + n; i < 200; i++) put(0);
            bad = want("a skipped place with a whole old list in it", 0, 0); break;
    case 2: n = mk(0, 3, 4); half(2, 256); rsx_sd_packet(200); for (u32 i = 0; i < 40; i++) put(0x3F800000u + i); for (u32 i = 0; i < n; i++) put(w[i]); for (u32 i = 40 + n; i < 200; i++) put(0);
            bad = want("a skipped place with half an old list (the crash)", 0, 0); break;
    case 3: n = mk(0, 3, 4); half(2 * PDR_EYE, 256); all(n, n); bad = want("a list without the part it needs", 0, 0); break;
    case 4: rsx_sd_packet(30); for (u32 i = 0; i < 29; i++) put(0); put(SD_LIST | 900); n = mk(PDF_PROJ, 5, 3); all(n, n); bad = want("a real list behind a skipped place that ends in a list's start", 5, 0); break;
    case 5: srand(7); for (u32 i = 0; i < 400000; i++) { n = mk((u32)rand() & 15, 1 + (u32)rand() % 96, (u32)rand() & 4095); for (int z = rand() % 6; z >= 0; z--) w[(u32)rand() % (rand() & 1 ? 16 : n)] = rand() & 1 ? (u32)rand() << 16 ^ (u32)rand() : w[(u32)rand() % n]; all(rand() & 3 ? n : 1 + (u32)rand() % 1100, n); }
            n = mk(PDF_PROJ, 5, 3); pd = sd = 0; all(n, n); bad = want("400,000 damaged lists, then a whole one", 5, 0); break;
    }
    return bad != 0;
}
