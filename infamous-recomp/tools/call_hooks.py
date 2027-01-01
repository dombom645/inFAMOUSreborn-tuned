"""Puts the calls of main_world.h, main_world2.h, main_sound.h, main_blocks.h, main_r17.h, main_r17b.h, main_r19.h, main_map.h, main_tv.h and some of zone_load.cpp and main_native.cpp into the lifted code (recompiled/ is
not in git). Run from infamous-recomp, after the hand edits: it adds lines. Does nothing where they already are; a fresh lift needs it again."""
import re
# hand-written replacements, by the name of the function called
NAT = ['0012FD88', '0012BD58', '000A0350',   # main_blocks.h
       '00383290', '00202598', '002065C0', '00208300', '002061E0', '0011F230', '00452AB0', '001E5040', '001E56B8', '00024A10', '003243F8', '001DB8B8',   # main_world.h
       '00189A08', '0021D4B0', '002B3418', '002B3DB8',   # main_world2.h
       '004FED30', '004FE4F8', '0050D4E8', '004FD140',   # main_sound.h
       '000B0880', '0014C6F0',   # finished earlier, but their callers still named the originals
       '001D7E50', '00114BC0', '00324160', '000B1470', '000B1730', '000EFDE0', '00362680', '00361A30', '0021A610', '000DB480', '0031F6B8', '0034B660',   # main_r17.h
       '00045F90', '00337B48', '00221F90', '0016A2A8', '00287058', '00098520', '000B0ED0', '0020A340', '0020AB18', '0025E190', '000B1608', '0021C6FC', '00444738', '0029B460',   # main_r17b.h
       '0037A1B0', '0009CCE8', '000EF4A8', '000F0990', '00298A50', '0025B7D8', '0014BAF8', '00280FB0', '00243220', '00388738', '00444270', '00448368', '004B72B0', '004B6068', '0028B960', '0034CE38',
       '002B9E80', '0032F708', '00251490', '00321FA0', '0022C1C8', '0036C810', '00362588', '00362820', '00019BB0', '00289FB8', '00449FC0']   # main_r19.h
OWN = ['0036C810', '00449FC0']   # these call themselves: inside them the original stays
JUMPS = ['00324160', '000EFDE0', '00361A30', '0021A610', '0031F6B8', '00221F90', '0020A340', '0021C6FC', '002223C8', '0041AA70', '0025B7D8', '00280FB0', '00243220', '00321FA0', '0022C1C8', '00289FB8', '00449FC0']   # also reached by a jump at the end of another function
GAME = {'00391688': 'main_map.h', '002D9C20': 'main_tv.h', '00182B68': 'main_tv.h', '00183508': 'main_tv.h'}   # ours has the name; the lifted one becomes func_X_game
EDITS = [   # function, text that must occur once in it, replacement, what has to be declared
    ('00249A30', 'ctx->lr = 0x00249E50; func_00249230(ctx); DRAIN_TRAMPOLINE(ctx);\n', 'ctx->lr = 0x00249E50; func_00249230(ctx); DRAIN_TRAMPOLINE(ctx);\n        func_00249A30_pause(ctx);\n', 'func_00249A30_pause', 'zone_load.cpp'),
    # the game's own fault: the search for a ledge to grab along the flight path never looks whether its tables are full. A very fast
    # flight finds more than 256 edges and writes over the list of parts behind them; the next step has a table of 32 on the stack. Full = nothing more is added
    ('001BB430', '        ctx->gpr[10] = vm_read64(ctx->gpr[1] + 0x670);\n        ctx->gpr[4] = ppc_rldicl(ctx->gpr[4], 0, 32);\n        ctx->gpr[9] = vm_read32(ctx->gpr[10] + 0x4);\n',
     '        ctx->gpr[10] = vm_read64(ctx->gpr[1] + 0x670);\n        if ((int32_t)vm_read32(ctx->gpr[10] + 0x4) >= (int32_t)vm_read32(ctx->gpr[10] + 0xC)) { ps3_grab_full(0); goto loc_001BBE60; }\n        ctx->gpr[4] = ppc_rldicl(ctx->gpr[4], 0, 32);\n        ctx->gpr[9] = vm_read32(ctx->gpr[10] + 0x4);\n', 'ps3_grab_full', 'main_native.cpp'),
    ('001B6758', '        ctx->gpr[29] = ctx->gpr[11] + (int64_t)(1);\n        ctx->gpr[9] = ctx->gpr[9] + ctx->gpr[0];\n        vm_write32(ctx->gpr[1] + 0x1C4, ctx->gpr[29]);\n',
     '        ctx->gpr[29] = ctx->gpr[11] + (int64_t)(1);\n        if ((int32_t)ctx->gpr[11] >= 32) { ps3_grab_full(1); ctx->gpr[29] = ctx->gpr[11]; ctx->gpr[9] = 31 * 4; }   /* the last place again */\n        ctx->gpr[9] = ctx->gpr[9] + ctx->gpr[0];\n        vm_write32(ctx->gpr[1] + 0x1C4, ctx->gpr[29]);\n', 'ps3_grab_full', 'main_native.cpp'),
    ('001B6758', '        ctx->gpr[29] = ctx->gpr[29] + (int64_t)(1);\n        ctx->gpr[9] = ctx->gpr[9] + ctx->gpr[10];\n        vm_write32(ctx->gpr[1] + 0x1C4, ctx->gpr[29]);\n',
     '        if ((int32_t)ctx->gpr[29] >= 32) { ps3_grab_full(2); ctx->gpr[29] = 31; ctx->gpr[9] = 31 * 4; }   /* the last place again */\n        ctx->gpr[29] = ctx->gpr[29] + (int64_t)(1);\n        ctx->gpr[9] = ctx->gpr[9] + ctx->gpr[10];\n        vm_write32(ctx->gpr[1] + 0x1C4, ctx->gpr[29]);\n', 'ps3_grab_full', 'main_native.cpp'),
    ('00361FB0', 'ctx->lr = 0x00361FC0; func_00456428(ctx);', 'ctx->lr = 0x00361FC0; func_00361FB0_run(ctx);', 'func_00361FB0_run', 'main_blocks.h'),
    ('0015D200', 'ctx->lr = 0x0015D630; func_00155448(ctx);', 'ctx->lr = 0x0015D630; func_00155448_air(ctx);', 'func_00155448_air', 'main_native.cpp'),
    ('0015DC28', 'ctx->lr = 0x0015DC74; func_00155448(ctx);', 'ctx->lr = 0x0015DC74; func_00155448_new(ctx);', 'func_00155448_new', 'main_native.cpp'),
]
INC = '#include "ppu_recomp.h"\n'
done = set(); own = set(); jumps = set()
for n in range(5):
    fn = 'recompiled/ppu_recomp_%03d.cpp' % n
    s = open(fn, encoding='latin1', newline='').read(); crlf = '\r\n' in s[:2000]
    if crlf: s = s.replace('\r\n', '\n')
    s0 = s; decl = ''
    for f, old, new, name, where in EDITS:
        i = s.find('\nvoid func_%s(ppu_context* ctx) {\n' % f)
        if i < 0: continue
        j = s.index('\n}\n', i); b = s[i:j]; done.add(f)
        if new in b: continue
        assert b.count(old) == 1, (fn, f, b.count(old)); s = s[:i] + b.replace(old, new) + s[j:]
        if 'void %s(' % name not in s + decl: decl += 'void %s(%s);   /* %s */\n' % (name, 'int' if name == 'ps3_grab_full' else 'ppu_context* ctx', where)
    k = 0
    for f in NAT:
        a = 'func_%s(ctx); DRAIN_TRAMPOLINE(ctx);' % f; i = s.find('\nvoid func_%s(ppu_context* ctx) {\n' % f) if f in OWN else -1; j = s.index('\n}\n', i) if i >= 0 else len(s)
        p = (s[:i], s[i:j], s[j:]) if i >= 0 else (s, '', ''); c = p[0].count(a) + p[2].count(a); k += c
        if not c: continue
        b = 'func_%s_nat(ctx); DRAIN_TRAMPOLINE(ctx);' % f; s = p[0].replace(a, b) + p[1] + p[2].replace(a, b)
        if 'void func_%s_nat(ppu_context* ctx);' % f not in s: decl += 'void func_%s_nat(ppu_context* ctx);   /* main_native.cpp */\n' % f
    for f in JUMPS:
        a = 'g_trampoline_fn = (void(*)(void*))func_%s;' % f; b = a.replace(f, f + '_nat'); c = s.count(a)
        if c or b in s: jumps.add(f)
        if not c: continue
        s = s.replace(a, b); k += c; d = 'void func_%s_nat(ppu_context* ctx);   /* main_native.cpp */\n' % f
        if d not in s and d not in decl: decl += d
    for f, where in GAME.items():
        a = '\nvoid func_%s(ppu_context* ctx) {' % f; b = '\nvoid func_%s_game(ppu_context* ctx) {' % f
        if a in s or b in s: own.add(f)
        if a in s: s = s.replace(a, b + '   /* ' + where + ' */')
    if s == s0: print(fn, 'has it'); continue
    i = s.index(INC) + len(INC); s = s[:i] + decl + s[i:]
    if crlf: s = s.replace('\n', '\r\n')
    open(fn, 'w', encoding='latin1', newline='').write(s); print(fn, 'calls', k)
assert len(done) == len({e[0] for e in EDITS}) and own == set(GAME) and jumps == set(JUMPS), (done, own, jumps)
