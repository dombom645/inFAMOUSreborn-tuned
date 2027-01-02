/* natives_542edebc6499.h -- the native.h of spu/jobmod_542edebc6499_e0080 (spu_natives_apply.py looks here too): a sound program of the mixer (w3).
 * INJECT 0x00013480 SK_RESAMPLE
 * INJECT 0x00012900 SK_MIX
 * INJECT 0x00013F80 SK_TO_FRAMES
 * INJECT 0x00014080 SK_FROM_FRAMES
 * INJECT 0x00015F20 SK_FINDBLOCK
 * (nothing else here is handwritten) */
#pragma once
#include "snd_kern.h"   /* the loops shared by the sound programs */
#define SK_RESAMPLE(ctx) SK_HOOK(ctx, jobmod_542edebc6499_e0080_rc_spu_func_00013480, sk_resample, 0x1D7C0u, SK_RES)
#define SK_MIX(ctx) SK_HOOK(ctx, jobmod_542edebc6499_e0080_rc_spu_func_00012900, sk_mix1, 0x0u, SK_MIX1)
#define SK_TO_FRAMES(ctx) SK_HOOK(ctx, jobmod_542edebc6499_e0080_rc_spu_func_00013F80, sk_inter, 0x1EBF0u, SK_INTER)
#define SK_FROM_FRAMES(ctx) SK_HOOK(ctx, jobmod_542edebc6499_e0080_rc_spu_func_00014080, sk_deint, 0x1EC90u, SK_DEINT)
#define SK_FINDBLOCK(ctx) SK_HOOK(ctx, jobmod_542edebc6499_e0080_rc_spu_func_00015F20, sk_find, 0x0u, SK_FIND)
