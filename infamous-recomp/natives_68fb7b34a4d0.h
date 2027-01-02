/* natives_68fb7b34a4d0.h -- the native.h of spu/jobmod_68fb7b34a4d0_e0080 (spu_natives_apply.py looks here too): a sound program of the mixer (w3).
 * INJECT 0x0000A800 SK_TO_FRAMES
 * INJECT 0x0000A900 SK_FROM_FRAMES
 * INJECT 0x00006AA0 SK_FINDBLOCK
 * (nothing else here is handwritten) */
#pragma once
#include "snd_kern.h"   /* the loops shared by the sound programs */
#define SK_TO_FRAMES(ctx) SK_HOOK(ctx, jobmod_68fb7b34a4d0_e0080_rc_spu_func_0000A800, sk_inter, 0xBE10u, SK_INTER)
#define SK_FROM_FRAMES(ctx) SK_HOOK(ctx, jobmod_68fb7b34a4d0_e0080_rc_spu_func_0000A900, sk_deint, 0xBEB0u, SK_DEINT)
#define SK_FINDBLOCK(ctx) SK_HOOK(ctx, jobmod_68fb7b34a4d0_e0080_rc_spu_func_00006AA0, sk_find, 0x0u, SK_FIND)
