/* rsx_postfx_patch.h -- the one change ambient occlusion needs in the game's shaders (rsx_postfx.h has the rest).
 *
 * The game keeps a baked brightness of the surroundings in the alpha of its normals picture, and the sun and room light programs are the
 * only ones that read it: indirect light x (0.5 * alpha + 0.5). That leaves no room for anything darker than one half. So while occlusion
 * is on, rsx_postfx.h stores the finished factor there, 0.5 * (alpha + 1) * occlusion, and these programs turn it back behind the texture
 * read: alpha = 2 * stored - 1. rsx_b1_pre[0].w says whether this frame does that; it is 0 otherwise, and then nothing changes.
 *
 * A program is meant when it normalizes what it read from a texture into h[R] and takes h[R] * K + K of its fourth component. Returns the
 * texture unit of the normals, -1 = another program (left alone) or no room. */
#ifndef RSX_POSTFX_PATCH_H
#define RSX_POSTFX_PATCH_H
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
static int pfx_group_end(const char* s, int i)   /* behind the bracket that closes the one at s[i] */
{
    int d = 0;
    for (int n = 0; s[i] && n < 400; i++, n++) { if (s[i] == '(') d++; else if (s[i] == ')' && !--d) return i + 1; }
    return -1;
}
static int pfx_patch_light(char* s, size_t cap)
{
    if (!strstr(s, "rsx_b1_pre[5]")) return -1;
    for (int r = 0; r < 8; r++) {
        char use[40], rd[40], nrm[96];
        snprintf(use, sizeof use, "((h[%d]).xyzw) * ", r); snprintf(rd, sizeof rd, " h[%d].xyzw = _v.xyzw; }", r);
        snprintf(nrm, sizeof nrm, "rsqrt(dot(((h[%d]).xyzw).xyz, ((h[%d]).xyzw).xyz))", r, r);
        if (!strstr(s, nrm)) continue;
        for (const char* p = strstr(s, use); p; p = strstr(p + 1, use)) {
            const int k = (int)(p - s) + (int)strlen(use), e = pfx_group_end(s, k);
            if (e < 0 || strncmp(s + e, " + ", 3) || strncmp(s + e + 3, s + k, (size_t)(e - k))) continue;
            const char* q = s + e + 3 + (e - k);
            if (strncmp(q, "); h[", 5)) continue;
            q += 5; while (*q >= '0' && *q <= '9') q++;
            if (strncmp(q, "].w = _v.w;", 11)) continue;
            char* at = NULL;                              /* the last value the register got before that */
            for (char* a = strstr(s, rd); a && a < p; a = strstr(a + 1, rd)) at = a;
            if (!at) continue;
            char* l = at; while (l > s && l[-1] != '\n') l--;
            const char* t = strstr(l, "(rsx_tex"); if (!t || t > at) continue;      /* rsx_tex[1].Sample( or, in programs with shadow maps, rsx_tex1.Sample( */
            t += 8; if (*t == '[') t++;
            const char* m = t; while (*m >= '0' && *m <= '9') m++;
            if (m == t || strncmp(m + (*m == ']'), ".Sample(", 8)) continue;
            const char* const n = strstr(at, nrm); if (!n) continue;
            char add[96]; const int an = snprintf(add, sizeof add, "\n    if (rsx_b1_pre[0].w > 0.5) h[%d].w = h[%d].w * 2.0 - 1.0;", r, r);
            const size_t len = strlen(s); if (len + (size_t)an + 1u > cap) return -1;
            const int unit = atoi(t); at += strlen(rd);
            memmove(at + an, at, len - (size_t)(at - s) + 1u); memcpy(at, add, (size_t)an);
            return unit;
        }
    }
    return -1;
}
#endif
